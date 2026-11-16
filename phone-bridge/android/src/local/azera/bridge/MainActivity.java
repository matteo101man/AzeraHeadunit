package local.azera.bridge;
import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.bluetooth.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.graphics.Color;
import android.net.Uri;
import android.os.*;
import android.provider.OpenableColumns;
import android.view.View;
import android.widget.*;
import java.io.IOException;

public final class MainActivity extends Activity {
    private BleLink link;private FileSender files;private TextView connection,transfer;
    private Button choose,retry,cancel;private boolean ready,fileBusy;
    private LinearLayout column;
    private final MicrophoneCapture microphone=new MicrophoneCapture();private TextView micStatus;private ProgressBar micLevel;
    private Button micStart,micStop;
    private MusicServer musicServer;private TextView musicStatus,musicText;private Button musicStart,musicStop;
    private int dp(int n){return (int)(n*getResources().getDisplayMetrics().density+.5f);}
    private TextView label(String value,int size){TextView t=new TextView(this);t.setText(value);t.setTextSize(size);t.setTextColor(Color.rgb(29,61,99));t.setPadding(dp(12),dp(12),dp(12),dp(12));column.addView(t);return t;}
    private Button button(String text,View.OnClickListener action){Button b=new Button(this);b.setText(text);b.setTextSize(18);b.setMinHeight(dp(56));b.setOnClickListener(action);column.addView(b,new LinearLayout.LayoutParams(-1,-2));return b;}
    public void onCreate(Bundle saved){
        super.onCreate(saved);ScrollView scroll=new ScrollView(this);column=new LinearLayout(this);column.setOrientation(LinearLayout.VERTICAL);column.setPadding(dp(20),dp(16),dp(20),dp(24));column.setBackgroundColor(Color.rgb(168,215,233));scroll.addView(column);setContentView(scroll);
        column.setOnApplyWindowInsetsListener((view,insets)->{view.setPadding(dp(20)+insets.getSystemWindowInsetLeft(),dp(16)+insets.getSystemWindowInsetTop(),dp(20)+insets.getSystemWindowInsetRight(),dp(24)+insets.getSystemWindowInsetBottom());return insets;});
        label("Azera phone bridge",28);connection=label("Enable receiving on the headunit, then connect your bridge.",18);
        files=new FileSender(getCacheDir(),new FileSender.Listener(){
            public void send(String message){runOnUiThread(()->{if(!link.send(3,message)){transfer.setText("Bridge not ready or queue full. Retry after connection is ready.");}});}
            public void status(String text,boolean busy){runOnUiThread(()->{transfer.setText(text);fileBusy=busy;buttons();});}
        });
        link=new BleLink(this,new BleLink.Listener(){
            public void state(boolean connected,String text){ready=connected;connection.setText(text);if(!connected)files.cancel(false);buttons();}
            public void message(int kind,String text){if(kind==3&&text.startsWith("AZF1 "))files.receive(text);}
            public void pinRequested(BleLink.PinReply reply){
                EditText pin=new EditText(MainActivity.this);pin.setSingleLine();pin.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);pin.setHint("Six-digit bridge PIN");
                new AlertDialog.Builder(MainActivity.this).setTitle("Pair Azera bridge").setMessage("Enter the PIN displayed by your bridge.").setView(pin)
                    .setPositiveButton("Pair",(dialog,which)->reply.submit(pin.getText().toString()))
                    .setNegativeButton("Cancel",(dialog,which)->{link.disconnect();ready=false;connection.setText("Pairing cancelled.");buttons();}).show();
            }
        });
        button("Scan for bridge",v->scan());button("Disconnect",v->{link.disconnect();ready=false;files.cancel(false);connection.setText("Disconnected.");buttons();});
        label("Send a file",24);transfer=label("Files are verified on the headunit before they appear in its inbox.",18);
        choose=button("Choose file",v->{Intent intent=new Intent(Intent.ACTION_OPEN_DOCUMENT);intent.addCategory(Intent.CATEGORY_OPENABLE);intent.setType("*/*");try{startActivityForResult(intent,71);}catch(ActivityNotFoundException e){transfer.setText("A document picker is not installed on this device.");}});
        retry=button("Retry file message",v->files.retry());cancel=button("Cancel transfer",v->files.cancel(true));
        label("Keep this app in the foreground during transfer. Up to 64 MiB per file. This companion uses the Azera ESP32 bridge.",16);buttons();
        label("Live lyrics from music",24);musicStatus=label("Stored lyrics take priority. Enable sharing to transcribe digital music from your headunit offline.",18);musicText=label("No music audio received.",20);
        musicServer=new MusicServer(this,new MusicServer.Listener(){
            public void state(String text,boolean busy){runOnUiThread(()->{musicStatus.setText(text);if(musicStart!=null)musicStart.setEnabled(!busy);if(musicStop!=null)musicStop.setEnabled(busy);});}
            public void text(String text){runOnUiThread(()->musicText.setText(text));}
        });
        musicStart=button("Enable lyrics sharing",v->{if(!musicServer.start())musicStatus.setText("The previous music source is still stopping. Try again shortly.");});
        musicStop=button("Stop lyrics sharing",v->musicServer.stop());musicStop.setEnabled(false);
        button("Copy lyrics pairing key",v->{try{byte[] key=MusicServer.pairingKey(this);StringBuilder text=new StringBuilder();for(byte b:key)text.append(String.format("%02x",b&255));android.content.ClipboardManager clipboard=(android.content.ClipboardManager)getSystemService(CLIPBOARD_SERVICE);clipboard.setPrimaryClip(ClipData.newPlainText("Azera lyrics pairing",text));java.util.Arrays.fill(key,(byte)0);musicStatus.setText("Pairing key copied. Keep this app open while sharing lyrics.");}catch(IOException error){musicStatus.setText("Cannot prepare lyrics pairing. Reopen the app and try again.");}});
        label("Microphone",24);micStatus=label("Local input preview. Live headunit audio transport is still being implemented.",18);
        micLevel=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);micLevel.setMax(32768);column.addView(micLevel,new LinearLayout.LayoutParams(-1,dp(28)));
        micStart=button("Start microphone preview",v->startMic());micStop=button("Stop microphone",v->microphone.stop());micStop.setEnabled(false);
    }
    private void startMic(){
        if(checkSelfPermission(Manifest.permission.RECORD_AUDIO)!=PackageManager.PERMISSION_GRANTED){requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO},73);return;}
        if(microphone.start(0,new MicrophoneCapture.Listener(){
            public void state(String text,boolean busy){runOnUiThread(()->{micStatus.setText(text);micStart.setEnabled(!busy);micStop.setEnabled(busy);});}
            public void level(int peak,long frames,long packets){runOnUiThread(()->micLevel.setProgress(peak));}
            public boolean packet(byte[] frame){return false;}
        })){micStart.setEnabled(false);micStop.setEnabled(true);micStatus.setText("Starting microphone...");}
    }
    private void buttons(){if(choose==null)return;choose.setEnabled(ready&&!fileBusy);retry.setEnabled(ready&&fileBusy);cancel.setEnabled(fileBusy);}
    private void scan(){
        String[] permissions=Build.VERSION.SDK_INT>=31?new String[]{Manifest.permission.BLUETOOTH_SCAN,Manifest.permission.BLUETOOTH_CONNECT}:new String[]{Manifest.permission.ACCESS_FINE_LOCATION};
        for(String p:permissions)if(checkSelfPermission(p)!=PackageManager.PERMISSION_GRANTED){requestPermissions(permissions,72);return;}
        try{link.scan();}catch(SecurityException e){connection.setText("Bluetooth permission is required.");}
    }
    public void onRequestPermissionsResult(int request,String[] permissions,int[] results){super.onRequestPermissionsResult(request,permissions,results);if(request==73){micStatus.setText(results.length>0&&results[0]==PackageManager.PERMISSION_GRANTED?"Microphone permission granted. Tap Start to preview input.":"Microphone permission was not granted.");return;}if(request==72){for(int r:results)if(r!=PackageManager.PERMISSION_GRANTED){connection.setText("Bluetooth permission was not granted.");return;}scan();}}
    protected void onActivityResult(int request,int result,Intent intent){
        super.onActivityResult(request,result,intent);if(request!=71||result!=RESULT_OK||intent==null||intent.getData()==null)return;
        Uri uri=intent.getData();String name="";
        try(Cursor cursor=getContentResolver().query(uri,new String[]{OpenableColumns.DISPLAY_NAME},null,null,null)){
            if(cursor!=null&&cursor.moveToFirst())name=cursor.getString(0);
        }catch(Exception e){transfer.setText("Cannot read the selected file name.");return;}
        files.start(()->{java.io.InputStream stream=getContentResolver().openInputStream(uri);if(stream==null)throw new IOException("File could not be opened");return stream;},name);
    }
    protected void onPause(){microphone.stop();if(musicServer!=null)musicServer.stop();super.onPause();}
    protected void onDestroy(){microphone.stop();if(musicServer!=null)musicServer.stop();if(link!=null)link.close();if(files!=null)files.close();super.onDestroy();}
    // Package-private hooks for the separately authorized lab instrumentation.
    // No exported intent accepts paths or starts a file transfer.
    boolean labReady(){return ready;}
    String labStatus(){return transfer.getText().toString();}
    String labConnection(){return connection.getText().toString();}
    void labScan(){scan();}
    void labSend(java.io.File source){files.start(()->new java.io.FileInputStream(source),source.getName());}
}
