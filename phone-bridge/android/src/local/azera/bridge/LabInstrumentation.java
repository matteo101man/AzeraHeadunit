package local.azera.bridge;
import android.app.Activity;
import android.app.Instrumentation;
import android.content.Intent;
import android.os.Bundle;
import android.os.SystemClock;
import java.io.File;

/** Shell-run test for the task AVD; no exported file-transfer activity. */
public final class LabInstrumentation extends Instrumentation {
    public void onCreate(Bundle arguments){super.onCreate(arguments);start();}
    public void onStart(){
        Bundle result=new Bundle();MainActivity activity=null;
        try{
            Intent intent=new Intent(getTargetContext(),MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            activity=(MainActivity)startActivitySync(intent);final MainActivity current=activity;
            runOnMainSync(current::labScan);boolean[] ready={false};long deadline=SystemClock.elapsedRealtime()+20000;
            while(SystemClock.elapsedRealtime()<deadline){runOnMainSync(()->ready[0]=current.labReady());if(ready[0])break;SystemClock.sleep(100);}
            if(!ready[0]){String[] state={""};runOnMainSync(()->state[0]=current.labConnection());throw new IllegalStateException("Secure BLE link was not ready: "+state[0]);}
            File source=new File(getTargetContext().getCacheDir(),"azera-lab.bin");
            if(!source.isFile()||source.length()!=512)throw new IllegalStateException("Expected private 512-byte test fixture");
            long transferStarted=SystemClock.elapsedRealtime();
            runOnMainSync(()->current.labSend(source));String[] status={""};deadline=SystemClock.elapsedRealtime()+180000;
            while(SystemClock.elapsedRealtime()<deadline){
                runOnMainSync(()->status[0]=current.labStatus());
                if(status[0].equals("File verified and saved on the headunit.")){
                    result.putString("status",status[0]);result.putInt("bytes",512);result.putString("transport","Android BluetoothGatt over netsim to authenticated virtual ESP32 service");
                    result.putLong("transferMillis",SystemClock.elapsedRealtime()-transferStarted);
                    runOnMainSync(current::finish);finish(Activity.RESULT_OK,result);return;
                }
                if(status[0].startsWith("Transfer rejected")||status[0].startsWith("Cannot prepare")||status[0].startsWith("No file acknowledgement"))throw new IllegalStateException(status[0]);
                SystemClock.sleep(100);
            }
            throw new IllegalStateException("File transfer did not finish: "+status[0]);
        }catch(Exception e){
            result.putString("error",e.toString());
            if(activity!=null){final MainActivity current=activity;runOnMainSync(current::finish);}
            finish(Activity.RESULT_CANCELED,result);
        }
    }
}
