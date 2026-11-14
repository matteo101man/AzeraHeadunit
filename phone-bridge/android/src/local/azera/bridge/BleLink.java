package local.azera.bridge;
import android.bluetooth.*;
import android.bluetooth.le.*;
import android.content.*;
import android.os.*;
import java.util.*;

/** One foreground central connection; reads/writes serialized on the main looper. */
@SuppressWarnings("deprecation")
public final class BleLink {
    public interface PinReply { void submit(String pin); }
    public interface Listener { void state(boolean ready,String text);void message(int kind,String text);void pinRequested(PinReply reply); }
    private final Context context;private final Listener listener;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final ArrayDeque<byte[]> pending=new ArrayDeque<>();
    private BluetoothLeScanner scanner;private BluetoothGatt gatt;
    private BluetoothGattCharacteristic tx,rx,ack;private BridgeWire wire=new BridgeWire();
    private boolean ready,busy,scanning,bondRetry;private long operationStarted;
    public BleLink(Context context,Listener listener){
        this.context=context;this.listener=listener;
        IntentFilter filter=new IntentFilter(BluetoothDevice.ACTION_PAIRING_REQUEST);
        if(Build.VERSION.SDK_INT>=33)context.registerReceiver(pairing,filter,Context.RECEIVER_EXPORTED);
        else context.registerReceiver(pairing,filter);
    }
    private final BroadcastReceiver pairing=new BroadcastReceiver(){public void onReceive(Context ignored,Intent intent){
        if(!BluetoothDevice.ACTION_PAIRING_REQUEST.equals(intent.getAction())||gatt==null)return;
        BluetoothDevice device=intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE);
        if(device==null||!device.getAddress().equals(gatt.getDevice().getAddress())||
                intent.getIntExtra(BluetoothDevice.EXTRA_PAIRING_VARIANT,-1)!=BluetoothDevice.PAIRING_VARIANT_PIN)return;
        BluetoothGatt current=gatt;
        listener.pinRequested(pin->{
            if(current!=gatt)return;
            if(!pin.matches("[0-9]{6}")){fail("Enter the six-digit PIN printed by the bridge, then reconnect.");return;}
            try{if(!device.setPin(pin.getBytes(java.nio.charset.StandardCharsets.US_ASCII)))fail("Pairing PIN was not accepted by Android.");}
            catch(SecurityException e){fail("Android requires pairing through system Bluetooth settings.");}
        });
    }};
    public void scan(){
        disconnect();BluetoothManager manager=(BluetoothManager)context.getSystemService(Context.BLUETOOTH_SERVICE);
        BluetoothAdapter adapter=manager==null?null:manager.getAdapter();
        if(adapter==null||!adapter.isEnabled()){listener.state(false,"Enable Bluetooth first.");return;}
        scanner=adapter.getBluetoothLeScanner();if(scanner==null){listener.state(false,"Bluetooth scanner unavailable.");return;}
        scanning=true;listener.state(false,"Scanning. Press BOOT on the bridge to open pairing.");
        scanner.startScan(Collections.singletonList(new ScanFilter.Builder().setServiceUuid(new ParcelUuid(BridgeWire.SERVICE)).build()),
                new ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(),scanCallback);
        ui.postDelayed(()->{if(scanning){scanner.stopScan(scanCallback);scanning=false;listener.state(false,"No bridge found. Open its pairing window and scan again.");}},15000);
    }
    private final ScanCallback scanCallback=new ScanCallback(){
        public void onScanResult(int type,ScanResult result){ui.post(()->{
            if(!scanning)return;scanning=false;scanner.stopScan(this);listener.state(false,"Connecting to bridge...");
            gatt=result.getDevice().connectGatt(context,false,callback,BluetoothDevice.TRANSPORT_LE);
        });}
        public void onScanFailed(int error){ui.post(()->fail("Bluetooth scan failed ("+error+")."));}
    };
    private final BluetoothGattCallback callback=new BluetoothGattCallback(){
        public void onConnectionStateChange(BluetoothGatt g,int status,int state){ui.post(()->{
            if(g!=gatt)return;
            if(status!=BluetoothGatt.GATT_SUCCESS||state==BluetoothProfile.STATE_DISCONNECTED){fail("Bridge disconnected ("+status+").");return;}
            if(state==BluetoothProfile.STATE_CONNECTED&&!g.discoverServices())fail("Cannot discover bridge services.");
        });}
        public void onServicesDiscovered(BluetoothGatt g,int status){ui.post(()->{
            if(g!=gatt)return;BluetoothGattService service=g.getService(BridgeWire.SERVICE);
            if(status!=0||service==null){fail("Bridge service missing.");return;}
            tx=service.getCharacteristic(BridgeWire.TX);rx=service.getCharacteristic(BridgeWire.RX);ack=service.getCharacteristic(BridgeWire.ACK);
            if(tx==null||rx==null||ack==null||(tx.getProperties()&BluetoothGattCharacteristic.PROPERTY_WRITE)==0||
                    (rx.getProperties()&BluetoothGattCharacteristic.PROPERTY_READ)==0||(ack.getProperties()&BluetoothGattCharacteristic.PROPERTY_WRITE)==0){fail("Incompatible bridge characteristics.");return;}
            listener.state(false,"Authenticating. Accept the bridge PIN pairing prompt.");busy=true;operationStarted=SystemClock.elapsedRealtime();
            if(!g.readCharacteristic(rx)){fail("Cannot start protected bridge read.");return;}
            ui.postDelayed(tick,200);
        });}
        public void onCharacteristicRead(BluetoothGatt g,BluetoothGattCharacteristic c,byte[] value,int status){byte[] copy=value.clone();ui.post(()->read(g,c,copy,status));}
        public void onCharacteristicRead(BluetoothGatt g,BluetoothGattCharacteristic c,int status){if(Build.VERSION.SDK_INT<33){byte[] copy=c.getValue()==null?new byte[0]:c.getValue().clone();ui.post(()->read(g,c,copy,status));}}
        public void onCharacteristicWrite(BluetoothGatt g,BluetoothGattCharacteristic c,int status){ui.post(()->{
            if(g!=gatt)return;if(status!=0){fail("Bridge write rejected ("+status+").");return;}
            if(c==tx&&!pending.isEmpty())pending.removeFirst();busy=false;pump();
        });}
    };
    private final Runnable tick=new Runnable(){public void run(){if(gatt==null)return;pump();ui.postDelayed(this,200);}};
    private void read(BluetoothGatt g,BluetoothGattCharacteristic c,byte[] value,int status){
        if(g!=gatt||c!=rx)return;
        if(status!=0){
            if(!bondRetry&&(status==BluetoothGatt.GATT_INSUFFICIENT_AUTHENTICATION||status==BluetoothGatt.GATT_INSUFFICIENT_ENCRYPTION)){
                bondRetry=true;listener.state(false,"Pair using the PIN printed by the bridge.");
                if(!g.getDevice().createBond())fail("Pairing could not start. Pair the bridge in Bluetooth settings.");
                else waitForBond(g,SystemClock.elapsedRealtime());
                return;
            }
            fail("Protected read failed ("+status+").");return;
        }
        if(value.length!=20){fail("Wrong bridge frame length.");return;}
        if(!ready){ready=true;listener.state(true,"Secure BLE link ready. Headunit receipt is checked separately.");}
        boolean empty=true;for(byte b:value)if(b!=0){empty=false;break;}
        if(empty){busy=false;return;}
        try{
            String text=wire.receive(value);
            if(text!=null){listener.message(wire.kind(),text);if(wire.kind()==1)send(2,text);}
            if(!write(ack,new byte[]{value[4],value[5]}))fail("Cannot acknowledge bridge frame.");
        }catch(Exception e){fail("Invalid bridge message: "+e.getMessage());}
    }
    private void pumpAuthentication(){if(gatt==null||rx==null)return;busy=true;operationStarted=SystemClock.elapsedRealtime();if(!gatt.readCharacteristic(rx))fail("Cannot retry authentication.");}
    private void waitForBond(BluetoothGatt current,long started){
        ui.postDelayed(()->{
            if(current!=gatt)return;
            if(current.getDevice().getBondState()==BluetoothDevice.BOND_BONDED){pumpAuthentication();return;}
            if(SystemClock.elapsedRealtime()-started>40000){fail("Pairing was not completed. Reconnect to try again.");return;}
            waitForBond(current,started);
        },500);
    }
    private void pump(){
        if(gatt==null)return;
        if(busy){if(SystemClock.elapsedRealtime()-operationStarted>45000)fail("Bluetooth operation timed out. Reconnect to retry.");return;}
        if(!ready)return;busy=true;operationStarted=SystemClock.elapsedRealtime();
        if(!pending.isEmpty()){if(!write(tx,pending.peekFirst()))fail("Cannot submit bridge frame.");}
        else if(!gatt.readCharacteristic(rx))fail("Cannot submit bridge read.");
    }
    private boolean write(BluetoothGattCharacteristic c,byte[] data){
        operationStarted=SystemClock.elapsedRealtime();busy=true;
        if(Build.VERSION.SDK_INT>=33)return gatt.writeCharacteristic(c,data,BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT)==BluetoothStatusCodes.SUCCESS;
        c.setWriteType(BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT);c.setValue(data);return gatt.writeCharacteristic(c);
    }
    public boolean send(int kind,String text){
        if(!ready)return false;
        int needed=Math.max(1,(text.getBytes(java.nio.charset.StandardCharsets.UTF_8).length+7)/8);
        if(needed>24||pending.size()+needed>32)return false;
        pending.addAll(wire.frames(kind,text));pump();return true;
    }
    private void fail(String text){disconnect();listener.state(false,text);}
    public void disconnect(){
        ui.removeCallbacksAndMessages(null);
        if(scanning&&scanner!=null)scanner.stopScan(scanCallback);scanning=false;
        if(gatt!=null){BluetoothGatt old=gatt;gatt=null;old.disconnect();old.close();}
        ready=busy=bondRetry=false;tx=rx=ack=null;pending.clear();wire=new BridgeWire();
    }
    public void close(){disconnect();context.unregisterReceiver(pairing);}
}
