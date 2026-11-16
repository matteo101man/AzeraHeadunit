package local.azera.bridge;
import android.content.Context;
import android.os.Build;
import java.io.*;
import java.net.*;
import java.security.SecureRandom;
import java.util.Arrays;
import java.util.concurrent.*;

/** Explicit foreground, paired LAN service for CE digital music PCM. No audio
 * capture, cloud API, automatic listening or Android SpeechRecognizer. */
final class MusicServer {
    interface Listener {void state(String text,boolean busy);void text(String text);}
    private final Context context;private final Listener listener;
    private final MusicTranscription music=new MusicTranscription();
    private final Object replies=new Object();
    private volatile boolean canceled;private volatile ServerSocket server;private volatile Socket socket;private volatile PairedChannel channel;
    private volatile long epoch;private long outgoing;private Thread owner;
    MusicServer(Context context,Listener listener){this.context=context.getApplicationContext();this.listener=listener;}
    static synchronized byte[] pairingKey(Context context)throws IOException{
        File file=new File(context.getFilesDir(),"lyrics-pair.key");byte[] key=new byte[32];
        if(file.exists()){try(FileInputStream in=new FileInputStream(file)){int at=0,n;while(at<32&&(n=in.read(key,at,32-at))>0)at+=n;if(at!=32||in.read()!=-1)throw new IOException("Invalid stored lyrics pairing profile");}return key;}
        new SecureRandom().nextBytes(key);try(FileOutputStream out=context.openFileOutput("lyrics-pair.key",Context.MODE_PRIVATE)){out.write(key);out.getFD().sync();}return key;
    }
    synchronized boolean busy(){return owner!=null&&owner.isAlive()||music.busy();}
    synchronized boolean start(){
        if(busy())return false;if(Build.VERSION.SDK_INT<28){listener.state("Paired lyrics transport requires Android 9 or later.",false);return false;}
        canceled=false;owner=new Thread(this::serve,"Azera paired digital lyrics");owner.start();return true;
    }
    void stop(){canceled=true;epoch=0;music.stop();PairedChannel c=channel;if(c!=null)c.close();Socket s=socket;if(s!=null)try{s.close();}catch(IOException ignored){}ServerSocket ss=server;if(ss!=null)try{ss.close();}catch(IOException ignored){}}
    private void reply(PairedChannel c,long session,int kind,long position,int flags,String text){
        synchronized(replies){if(canceled||channel!=c||epoch!=session)return;try{if(++outgoing>0xffffffffL)throw new IOException("Result epoch exhausted");c.send(MusicWire.response(kind,session,outgoing,position,flags,text));}catch(Exception error){c.close();music.stop();}}
    }
    private void serve(){
        ScheduledExecutorService heartbeats=Executors.newSingleThreadScheduledExecutor(r->{Thread t=new Thread(r,"Azera lyrics keepalive");t.setDaemon(true);return t;});
        try(ServerSocket listening=new ServerSocket()){
            listening.bind(new InetSocketAddress("0.0.0.0",32415),1);listening.setSoTimeout(1000);server=listening;
            listener.state("Lyrics sharing enabled on Wi-Fi port 32415. Pair the headunit; music PCM only.",true);
            while(!canceled){
                Socket accepted;try{accepted=listening.accept();}catch(SocketTimeoutException wait){continue;}socket=accepted;
                PairedChannel current=null;ScheduledFuture<?> pulse=null;
                try{
                    byte[] key=pairingKey(context);try{current=new PairedChannel(accepted,key);}finally{Arrays.fill(key,(byte)0);}
                    channel=current;epoch=0;outgoing=0;final PairedChannel c=current;
                    pulse=heartbeats.scheduleAtFixedRate(()->{if(channel==c&&!canceled)try{c.send(new byte[0]);}catch(Exception error){c.close();}},1,1,TimeUnit.SECONDS);
                    listener.state("Paired headunit connected. Waiting for digital music.",true);long next=0;boolean ended=false;
                    while(!canceled){
                        byte[] packet=c.receive();if(packet.length==0)continue;MusicWire.Message message;
                        try{message=MusicWire.parse(packet);}finally{Arrays.fill(packet,(byte)0);}
                        try{
                            if(message.kind==MusicWire.START){
                                if(epoch!=0&&message.epoch==epoch)throw new IOException("Music epoch replay");
                                if(music.busy()){music.stop();throw new IOException("Previous source is still retiring; reconnect after it stops");}
                                epoch=message.epoch;next=1;ended=false;final long session=epoch;
                                if(!music.start(context,session,message.position,new MusicTranscription.Listener(){
                                    public void phase(long e,int code){reply(c,e,MusicWire.STATUS,message.position,code,code==1?"Ready for digital music":code==2?"Offline recognition unavailable":code==3?"Music segment finished":"Preparing offline recognition");}
                                    public void state(long e,String text){if(epoch==e&&channel==c)listener.state(text,true);}
                                    public void text(long e,long position,String text,boolean complete){reply(c,e,MusicWire.TEXT,position,complete?1:0,text);if(epoch==e&&channel==c)listener.text(text);}
                                }))throw new IOException("Recognition owner busy");
                            }else{
                                if(ended||message.epoch!=epoch||message.sequence!=next||next>=0xffffffffL)throw new IOException("Stale or discontinuous music source");
                                if(message.kind==MusicWire.PCM){if(!music.offer(epoch,next,message.position,message.payload))throw new IOException("Music PCM was not ready or its bounded queue is full");}
                                else{music.finish(epoch);ended=true;}
                                next++;
                            }
                        }finally{Arrays.fill(message.payload,(byte)0);}
                    }
                }catch(Exception error){if(!canceled)listener.state("Lyrics connection ended: "+error.getMessage(),true);}
                finally{if(pulse!=null)pulse.cancel(false);epoch=0;music.stop();channel=null;if(current!=null)current.close();try{accepted.close();}catch(IOException ignored){}socket=null;}
            }
        }catch(Exception error){if(!canceled)listener.state("Lyrics sharing unavailable: "+error.getMessage(),false);}
        finally{heartbeats.shutdownNow();server=null;channel=null;socket=null;music.stop();listener.state("Lyrics sharing stopped.",false);}
    }
}
