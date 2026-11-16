package local.azera.bridge;
import android.content.Context;
import android.os.SystemClock;
import org.json.JSONArray;
import org.json.JSONObject;
import org.vosk.Model;
import org.vosk.Recognizer;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.TimeUnit;

/** Offline recognition of authenticated digital PCM. No SpeechRecognizer,
 * AudioRecord, MediaRecorder, microphone permission request or network upload.
 * One retained worker owns the model and recognizer until native close returns.
 */
public final class MusicTranscription {
    public interface Listener {
        default void phase(long epoch,int code){}
        void state(long epoch,String state);
        void text(long epoch,long positionMs,String text,boolean complete);
    }
    private static final class Frame {final byte[] pcm;Frame(byte[] p){pcm=p.clone();}}
    private final ArrayBlockingQueue<Frame> queue=new ArrayBlockingQueue<>(4);
    private volatile boolean canceled,ready,ending;
    private Thread worker;
    private long epoch,next,accepted,startMs;
    public synchronized boolean busy(){return worker!=null&&worker.isAlive();}
    public synchronized boolean ready(){return busy()&&ready&&!canceled&&!ending;}
    public synchronized boolean start(Context context,long session,long positionMs,Listener listener){
        if(busy()||session<=0||session>0xffffffffL||positionMs<0||positionMs>86400000L)return false;
        canceled=ready=ending=false;epoch=session;next=1;accepted=0;startMs=positionMs;clearQueue();
        final Context app=context.getApplicationContext();worker=new Thread(()->run(app,session,listener),"Azera music PCM recognition");worker.start();return true;
    }
    public synchronized boolean offer(long session,long sequence,long positionMs,byte[] pcm){
        if(!ready()||session!=epoch||sequence!=next||sequence>=0xffffffffL||pcm==null||pcm.length<2||pcm.length>32000||(pcm.length&1)!=0)return false;
        long expected=startMs+accepted*1000/16000;
        if(Math.abs(positionMs-expected)>2)return false;
        if(!queue.offer(new Frame(pcm)))return false;accepted+=pcm.length/2;next++;return true;
    }
    public synchronized void finish(long session){if(session==epoch&&busy())ending=true;}
    public synchronized void stop(){canceled=true;ready=false;clearQueue();}
    private void clearQueue(){Frame frame;while((frame=queue.poll())!=null)Arrays.fill(frame.pcm,(byte)0);}
    private void run(Context context,long session,Listener listener){
        Model model=null;Recognizer recognizer=null;long processed=0,lastInput=SystemClock.elapsedRealtime();String last="";boolean lastFinal=false;
        try {
            listener.phase(session,0);listener.state(session,"Preparing offline music recognition");
            model=new Model(MusicModel.install(context,()->canceled).getAbsolutePath());if(canceled)return;
            recognizer=new Recognizer(model,16000);recognizer.setWords(true);recognizer.setPartialWords(true);ready=true;listener.phase(session,1);listener.state(session,"Ready for digital music PCM");
            while(!canceled){
                Frame frame=queue.poll(100,TimeUnit.MILLISECONDS);
                if(frame==null){if(ending)break;if(SystemClock.elapsedRealtime()-lastInput>15000)throw new IllegalStateException("Digital music source timed out");continue;}
                String json;boolean complete;
                try{complete=recognizer.acceptWaveForm(frame.pcm,frame.pcm.length);processed+=frame.pcm.length/2;json=complete?recognizer.getResult():recognizer.getPartialResult();}
                finally{Arrays.fill(frame.pcm,(byte)0);}
                lastInput=SystemClock.elapsedRealtime();JSONObject result=new JSONObject(json);String text=result.optString(complete?"text":"partial","");
                if(!canceled&&!text.isEmpty()&&(!text.equals(last)||complete&&!lastFinal)&&text.getBytes(StandardCharsets.UTF_8).length<=2048){
                    JSONArray words=result.optJSONArray(complete?"result":"partial_result");long at=startMs+processed*1000/16000;
                    if(words!=null&&words.length()>0)at=startMs+(long)(words.getJSONObject(words.length()-1).getDouble("end")*1000);
                    listener.text(session,Math.min(at,86400000L),text,complete);last=text;lastFinal=complete;
                }
            }
            if(!canceled){JSONObject result=new JSONObject(recognizer.getFinalResult());String text=result.optString("text","");if(!text.isEmpty()&&text.getBytes(StandardCharsets.UTF_8).length<=2048)listener.text(session,startMs+processed*1000/16000,text,true);listener.phase(session,3);listener.state(session,"Music recognition finished");}
        } catch(Exception|LinkageError error){if(!canceled){listener.phase(session,2);listener.state(session,"Music recognition unavailable: "+error.getMessage());}}
        finally{ready=false;clearQueue();if(recognizer!=null)recognizer.close();if(model!=null)model.close();}
    }
}
