package local.azera.bridge;
import android.app.Activity;
import android.app.Instrumentation;
import android.content.Intent;
import android.os.Bundle;
import android.os.SystemClock;
import android.util.Base64;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicReference;

/** Shell-only task-AVD capture test. Host microphone must be disabled by runner.
 * Only its injected synthetic tone may be returned as a wire fixture. */
public final class MicrophoneInstrumentation extends Instrumentation {
    private boolean denied;
    public void onCreate(Bundle arguments){super.onCreate(arguments);denied=arguments!=null&&"yes".equals(arguments.getString("denied"));start();}
    private static byte[] request(long ticket){byte[] p=new byte[16];p[0]='A';p[1]='Z';p[2]='Q';p[3]='1';for(int i=0;i<4;i++){p[4+i]=(byte)(7L>>(8*i));p[8+i]=(byte)(ticket>>(8*i));}p[12]=2;return p;}
    public void onStart(){
        Bundle result=new Bundle();MainActivity activity=null;MicrophoneCapture mic=new MicrophoneCapture();
        AtomicInteger peak=new AtomicInteger(),packets=new AtomicInteger(),levels=new AtomicInteger();AtomicReference<byte[]> first=new AtomicReference<>();AtomicReference<String> status=new AtomicReference<>("");
        try{
            activity=(MainActivity)startActivitySync(new Intent(getTargetContext(),MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));waitForIdleSync();
            if(!mic.start(7,new MicrophoneCapture.Listener(){
                public void state(String text,boolean busy){status.set(text);if(busy){Bundle progress=new Bundle();progress.putString("microphoneRecording","ready");sendStatus(1,progress);}}
                public void level(int value,long frames,long sent){peak.accumulateAndGet(value,Math::max);levels.incrementAndGet();}
                public boolean packet(byte[] frame){boolean nonzero=false;for(int i=32;i<frame.length;i++)if(frame[i]!=0){nonzero=true;break;}if(nonzero)first.compareAndSet(null,frame.clone());packets.incrementAndGet();return true;}
            }))throw new IllegalStateException("Capture owner was busy");
            long deadline=SystemClock.elapsedRealtime()+(denied?2500:9000),ticket=1;boolean duplicateRejected=false;
            while(SystemClock.elapsedRealtime()<deadline){
                byte[] credit=request(ticket);if(mic.request(credit)){duplicateRejected|=!mic.request(credit);ticket++;}
                if((packets.get()>=12&&first.get()!=null)||(denied&&status.get().startsWith("Microphone unavailable:")))break;
                SystemClock.sleep(20);
            }
            mic.stop();deadline=SystemClock.elapsedRealtime()+3000;while(mic.busy()&&SystemClock.elapsedRealtime()<deadline)SystemClock.sleep(10);
            if(mic.busy())throw new IllegalStateException("Microphone did not join after stop");
            result.putBoolean("joined",true);result.putInt("peak",peak.get());result.putInt("packets",packets.get());result.putInt("levelUpdates",levels.get());result.putBoolean("duplicateCreditRejected",duplicateRejected);result.putString("status",status.get());
            if(denied){if(packets.get()!=0||!status.get().startsWith("Microphone unavailable:"))throw new IllegalStateException("Denied capture was not refused");}
            else{
                if(packets.get()<12||peak.get()==0||first.get()==null||!duplicateRejected)throw new IllegalStateException("No fresh nonzero stream: "+status.get()+", packets="+packets.get()+", peak="+peak.get());
                result.putString("syntheticFrame",Base64.encodeToString(first.get(),Base64.NO_WRAP));
            }
            final MainActivity current=activity;runOnMainSync(current::finish);finish(Activity.RESULT_OK,result);
        }catch(Exception e){mic.stop();result.putString("error",e.toString());if(activity!=null){final MainActivity current=activity;runOnMainSync(current::finish);}finish(Activity.RESULT_CANCELED,result);}
    }
}
