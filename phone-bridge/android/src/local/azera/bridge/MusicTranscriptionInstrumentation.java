package local.azera.bridge;
import android.app.Activity;
import android.app.Instrumentation;
import android.os.Bundle;
import android.os.SystemClock;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.util.Arrays;
import java.util.concurrent.atomic.AtomicReference;

/** Task-emulator test of supplied file PCM through the real offline model.
 * This does not launch an Activity or ask for microphone permission. */
public final class MusicTranscriptionInstrumentation extends Instrumentation {
    public void onCreate(Bundle args){super.onCreate(args);start();}
    public void onStart(){
        Bundle output=new Bundle();MusicTranscription music=new MusicTranscription();JSONArray transcripts=new JSONArray();AtomicReference<String> state=new AtomicReference<>("");
        try {
            File file=new File(getTargetContext().getFilesDir(),"lyrics-test.pcm");ByteArrayOutputStream data=new ByteArrayOutputStream();
            try(FileInputStream in=new FileInputStream(file)){byte[] b=new byte[16384];int n;while((n=in.read(b))!=-1){if(data.size()+n>4*1024*1024)throw new IllegalStateException("PCM fixture too large");data.write(b,0,n);}}
            byte[] pcm=data.toByteArray();if(pcm.length<32000||(pcm.length&1)!=0)throw new IllegalStateException("Invalid 16 kHz mono fixture");
            if(!music.start(getTargetContext(),71,4000,new MusicTranscription.Listener(){
                public void state(long epoch,String value){state.set(value);}
                public void text(long epoch,long position,String text,boolean complete){try{synchronized(transcripts){transcripts.put(new JSONObject().put("epoch",epoch).put("positionMs",position).put("text",text).put("complete",complete));}}catch(Exception e){throw new IllegalStateException(e);}}
            }))throw new IllegalStateException("Recognition worker busy");
            long deadline=SystemClock.elapsedRealtime()+90000;while(!music.ready()&&music.busy()&&SystemClock.elapsedRealtime()<deadline)SystemClock.sleep(30);
            if(!music.ready())throw new IllegalStateException(state.get());
            int offset=0;long sequence=1;boolean replayRejected=false;
            while(offset<pcm.length&&SystemClock.elapsedRealtime()<deadline){
                byte[] chunk=Arrays.copyOfRange(pcm,offset,Math.min(offset+3200,pcm.length));long at=4000+(offset/2)*1000L/16000;
                if(music.offer(71,sequence,at,chunk)){replayRejected|=!music.offer(71,sequence,at,chunk);offset+=chunk.length;sequence++;}else SystemClock.sleep(10);
                Arrays.fill(chunk,(byte)0);
            }
            if(offset!=pcm.length)throw new IllegalStateException("PCM pipeline timed out");music.finish(71);
            while(music.busy()&&SystemClock.elapsedRealtime()<deadline)SystemClock.sleep(30);
            if(music.busy())throw new IllegalStateException("Native model owner has not joined");
            if(transcripts.length()==0||!replayRejected)throw new IllegalStateException("No recognized text or sequence enforcement: "+state.get());
            output.putString("transcripts",transcripts.toString());output.putString("state",state.get());output.putBoolean("joined",true);output.putBoolean("replayRejected",replayRejected);output.putInt("pcmBytes",pcm.length);output.putBoolean("microphonePermissionRequested",false);output.putBoolean("offlineModelExecuted",true);finish(Activity.RESULT_OK,output);
        }catch(Exception error){music.stop();output.putString("error",error.toString());output.putString("state",state.get());finish(Activity.RESULT_CANCELED,output);}
    }
}
