package local.azera.bridge;
import android.app.Activity;
import android.app.Instrumentation;
import android.os.Bundle;
import android.os.SystemClock;
import java.io.File;
import java.util.Arrays;
import java.util.concurrent.atomic.AtomicReference;

/** Keeps the actual paired service alive for host-driven PCM/result tests. */
public final class MusicServerInstrumentation extends Instrumentation {
    public void onCreate(Bundle args){super.onCreate(args);start();}
    public void onStart(){Bundle output=new Bundle();AtomicReference<String> state=new AtomicReference<>("");MusicServer server=null;
        try{
            Arrays.fill(MusicServer.pairingKey(getTargetContext()),(byte)0);
            File stop=new File(getTargetContext().getCacheDir(),"lyrics-server.stop");if(stop.exists()&&!stop.delete())throw new IllegalStateException("Old test stop flag could not retire");
            server=new MusicServer(getTargetContext(),new MusicServer.Listener(){public void state(String text,boolean busy){state.set(text);}public void text(String text){}});
            if(!server.start())throw new IllegalStateException("Service owner busy");
            long until=SystemClock.elapsedRealtime()+180000;while(!stop.exists()&&SystemClock.elapsedRealtime()<until&&server.busy())SystemClock.sleep(50);
            server.stop();until=SystemClock.elapsedRealtime()+10000;while(server.busy()&&SystemClock.elapsedRealtime()<until)SystemClock.sleep(20);
            if(server.busy())throw new IllegalStateException("Service/model owner has not joined");output.putBoolean("joined",true);output.putString("state",state.get());finish(Activity.RESULT_OK,output);
        }catch(Exception error){if(server!=null)server.stop();output.putString("error",error.toString());finish(Activity.RESULT_CANCELED,output);}
    }
}
