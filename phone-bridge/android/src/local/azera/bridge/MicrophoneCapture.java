package local.azera.bridge;
import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.AudioTimestamp;
import android.media.MediaRecorder;
import android.os.Build;
import java.util.concurrent.ArrayBlockingQueue;

/** Explicit foreground PCM capture. No network, files or background service.
 * A transport must authenticate before supplying epoch/credits and must consume
 * packet callbacks synchronously into a bounded nonblocking send queue. */
public final class MicrophoneCapture {
    public interface Listener {
        void state(String text,boolean busy);
        void level(int peak,long frames,long packets);
        boolean packet(byte[] frame);
    }
    private static final class Credit {
        final MicrophoneWire.Request request;final long received;
        Credit(MicrophoneWire.Request request){this.request=request;received=System.nanoTime();}
    }
    private final ArrayBlockingQueue<Credit> credits=new ArrayBlockingQueue<>(4);
    private volatile boolean cancel;
    private Thread worker;private long epoch,lastTicket;
    public synchronized boolean busy(){return worker!=null&&worker.isAlive();}
    public synchronized boolean start(long session,Listener listener){
        if(busy()||session<0||session>0xffffffffL)return false;
        cancel=false;credits.clear();epoch=session;lastTicket=0;
        worker=new Thread(()->capture(listener),"Azera microphone");worker.start();return true;
    }
    public synchronized boolean request(byte[] bytes){
        if(!busy()||cancel||epoch==0)return false;
        final MicrophoneWire.Request request;
        try{request=MicrophoneWire.request(bytes);}catch(IllegalArgumentException e){return false;}
        if(request.source!=2||request.epoch!=epoch||request.ticket<=lastTicket)return false;
        if(!credits.offer(new Credit(request)))return false;lastTicket=request.ticket;return true;
    }
    public synchronized void stop(){cancel=true;credits.clear();if(worker!=null)worker.interrupt();}
    private void capture(Listener listener){
        AudioRecord record=null;String outcome="Microphone stopped.";long frames=0,packets=0,readSamples=0,sequence=0;
        try{
            int minimum=AudioRecord.getMinBufferSize(16000,AudioFormat.CHANNEL_IN_MONO,AudioFormat.ENCODING_PCM_16BIT);
            if(minimum<=0)throw new IllegalStateException("16 kHz mono input is unavailable.");
            AudioRecord.Builder builder=new AudioRecord.Builder().setAudioSource(MediaRecorder.AudioSource.VOICE_RECOGNITION)
                .setAudioFormat(new AudioFormat.Builder().setEncoding(AudioFormat.ENCODING_PCM_16BIT).setSampleRate(16000).setChannelMask(AudioFormat.CHANNEL_IN_MONO).build())
                .setBufferSizeInBytes(Math.max(minimum,5120));
            if(Build.VERSION.SDK_INT>=30)builder.setPrivacySensitive(true);
            record=builder.build();
            if(record.getState()!=AudioRecord.STATE_INITIALIZED||record.getSampleRate()!=16000)throw new IllegalStateException("Microphone could not initialize at 16 kHz.");
            if(cancel)return;
            record.startRecording();if(record.getRecordingState()!=AudioRecord.RECORDSTATE_RECORDING)throw new IllegalStateException("Microphone did not start.");
            listener.state(epoch==0?"Local microphone preview; headunit audio transport is not connected.":"Capturing; waiting for headunit audio credits.",true);
            short[] pcm=new short[320];AudioTimestamp timestamp=new AudioTimestamp();int used=0;long firstSample=0,lastData=System.nanoTime(),lastLevel=0;
            while(!cancel){
                if(used==0)firstSample=readSamples;
                int n=record.read(pcm,used,320-used,AudioRecord.READ_NON_BLOCKING);
                if(n<0)throw new IllegalStateException("Microphone read failed: "+n);
                if(n==0){if(System.nanoTime()-lastData>3000000000L)throw new IllegalStateException("Microphone audio stopped arriving.");Thread.sleep(5);continue;}
                lastData=System.nanoTime();used+=n;readSamples+=n;if(used<320)continue;
                frames++;int peak=0;for(short value:pcm)peak=Math.max(peak,Math.abs((int)value));
                long now=System.nanoTime();if(now-lastLevel>=100000000L){listener.level(peak,frames,packets);lastLevel=now;}
                // API timestamp is tied to actual captured frame position; a
                // delayed AudioRecord read must not freshen old queued audio.
                if(record.getTimestamp(timestamp,AudioTimestamp.TIMEBASE_MONOTONIC)==AudioRecord.SUCCESS){
                    long captured=timestamp.nanoTime+(firstSample-timestamp.framePosition)*1000000000L/16000L;
                    Credit credit=credits.peek();
                    while(credit!=null&&now-credit.received>200000000L){credits.poll();credit=credits.peek();}
                    if(credit!=null&&captured>=credit.received&&captured<=now&&now-captured<=200000000L){
                        credits.poll();if(sequence==0xffffffffL)throw new IllegalStateException("Microphone session is exhausted. Reconnect.");
                        byte[] frame=MicrophoneWire.frame(credit.request,++sequence,pcm);
                        if(!cancel&&listener.packet(frame))packets++;
                    }
                }
                used=0;
            }
        }catch(InterruptedException e){outcome="Microphone stopped.";Thread.currentThread().interrupt();}
        catch(Exception e){outcome="Microphone unavailable: "+e.getMessage();}
        finally{
            credits.clear();
            if(record!=null){try{record.stop();}catch(IllegalStateException ignored){}record.release();}
            listener.level(0,frames,packets);listener.state(outcome,false);
        }
    }
}
