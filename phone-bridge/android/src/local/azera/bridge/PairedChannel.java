package local.azera.bridge;
import java.io.*;
import java.net.Socket;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.SecureRandom;
import java.util.Arrays;
import java.util.concurrent.*;
import javax.crypto.Cipher;
import javax.crypto.Mac;
import javax.crypto.spec.IvParameterSpec;
import javax.crypto.spec.SecretKeySpec;

/** Server half of the same random-PSK channel used by CE. Each service has its
 * own pairing key; read and write locks are separate for duplex PCM/results.
 * A write deadline closes only this owned socket, never kills a worker thread.
 */
final class PairedChannel implements AutoCloseable {
    static final int MAX=32768;
    private static final ScheduledExecutorService DEADLINES=Executors.newSingleThreadScheduledExecutor(task->{Thread t=new Thread(task,"Azera socket deadlines");t.setDaemon(true);return t;});
    private final Socket socket;private final InputStream input;private final OutputStream output;
    private final Object sendLock=new Object(),readLock=new Object();
    private byte[] tx,rx;private long sent,received;private volatile boolean closed;
    private static byte[] mac(byte[] key,byte[] data)throws Exception{Mac m=Mac.getInstance("HmacSHA512");m.init(new SecretKeySpec(key,"HmacSHA512"));return m.doFinal(data);}
    private static byte[] concat(byte[] a,byte[] b){byte[] out=Arrays.copyOf(a,a.length+b.length);System.arraycopy(b,0,out,a.length,b.length);return out;}
    private byte[] exact(int n)throws IOException{byte[] b=new byte[n];int at=0;while(at<n){int count=input.read(b,at,n-at);if(count<0)throw new EOFException("Paired connection ended");at+=count;}return b;}
    private void write(byte[] data)throws Exception{
        ScheduledFuture<?> deadline=DEADLINES.schedule(()->{try{socket.close();}catch(IOException ignored){}},5,TimeUnit.SECONDS);
        try{output.write(data);output.flush();}finally{deadline.cancel(false);}
    }
    PairedChannel(Socket socket,byte[] key)throws Exception{
        if(key.length!=32)throw new IOException("Random 256-bit pairing key required");
        this.socket=socket;socket.setSoTimeout(10000);input=socket.getInputStream();output=socket.getOutputStream();
        try {
            byte[] hello=exact(40);if(!Arrays.equals(Arrays.copyOf(hello,8),"AZPC0001".getBytes(StandardCharsets.US_ASCII)))throw new IOException("Wrong paired protocol");
            byte[] nonce=new byte[32];new SecureRandom().nextBytes(nonce);byte[] transcript=concat(hello,nonce);
            write(concat(nonce,mac(key,concat(transcript,new byte[]{'P'}))));
            if(!MessageDigest.isEqual(exact(64),mac(key,concat(transcript,new byte[]{'C'}))))throw new IOException("Pairing authentication failed");
            byte[] prk=mac(transcript,key);
            tx=Arrays.copyOf(mac(prk,concat("AZPC PC to CE v1".getBytes(StandardCharsets.US_ASCII),new byte[]{1})),32);
            rx=Arrays.copyOf(mac(prk,concat("AZPC CE to PC v1".getBytes(StandardCharsets.US_ASCII),new byte[]{1})),32);Arrays.fill(prk,(byte)0);
        }catch(Exception error){close();throw error;}
    }
    private static byte[] crypt(int mode,byte[] key,byte[] header,byte[] data)throws Exception{
        byte[] nonce=new byte[12];System.arraycopy(header,4,nonce,4,8);Cipher cipher=Cipher.getInstance("ChaCha20-Poly1305");
        cipher.init(mode,new SecretKeySpec(key,"ChaCha20"),new IvParameterSpec(nonce));cipher.updateAAD(header);return cipher.doFinal(data);
    }
    byte[] receive()throws Exception{synchronized(readLock){
        try{if(closed||received==Long.MAX_VALUE)throw new IOException("Channel closed");byte[] header=exact(12);ByteBuffer view=ByteBuffer.wrap(header).order(ByteOrder.LITTLE_ENDIAN);int n=view.getInt();long sequence=view.getLong();if(n<0||n>MAX||sequence!=received)throw new IOException("Invalid record size or sequence");byte[] plain=crypt(Cipher.DECRYPT_MODE,rx,header,exact(n+16));if(closed){Arrays.fill(plain,(byte)0);throw new IOException("Channel closed");}received++;return plain;}
        catch(Exception error){close();throw error;}
    }}
    void send(byte[] data)throws Exception{synchronized(sendLock){
        try{if(closed||sent==Long.MAX_VALUE||data.length>MAX)throw new IOException("Invalid or closed channel");byte[] header=ByteBuffer.allocate(12).order(ByteOrder.LITTLE_ENDIAN).putInt(data.length).putLong(sent).array();write(concat(header,crypt(Cipher.ENCRYPT_MODE,tx,header,data)));sent++;}
        catch(Exception error){close();throw error;}
    }}
    public void close(){closed=true;try{socket.close();}catch(IOException ignored){}if(tx!=null)Arrays.fill(tx,(byte)0);if(rx!=null)Arrays.fill(rx,(byte)0);}
}
