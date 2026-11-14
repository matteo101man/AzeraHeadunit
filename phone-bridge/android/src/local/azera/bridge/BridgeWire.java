package local.azera.bridge;
import java.nio.ByteBuffer;
import java.nio.charset.*;
import java.util.*;
import java.util.zip.CRC32;

/** Existing ESP32/CE 20-byte frame, not Android Auto or a Bluetooth file profile. */
public final class BridgeWire {
    public static final UUID SERVICE=UUID.fromString("83F6A100-97A8-4ED7-9DE9-47C8EF236A10");
    public static final UUID TX=UUID.fromString("83F6A100-97A8-4ED7-9DE9-47C8EF236A11");
    public static final UUID RX=UUID.fromString("83F6A100-97A8-4ED7-9DE9-47C8EF236A12");
    public static final UUID ACK=UUID.fromString("83F6A100-97A8-4ED7-9DE9-47C8EF236A13");
    private int next=1,expected,kind;private boolean assembling;
    private byte[] previous;private final java.io.ByteArrayOutputStream message=new java.io.ByteArrayOutputStream(192);
    static long crc(byte[] bytes,int count){CRC32 c=new CRC32();c.update(bytes,0,count);return c.getValue();}
    public static int sequence(byte[] f){return (f[4]&255)|((f[5]&255)<<8);}
    public static boolean valid(byte[] f){
        if(f.length!=20||f[0]!=65||f[1]!=90||f[2]!=1||f[3]<1||f[3]>4||(f[6]&255)>8||(f[7]&~3)!=0)return false;
        int n=f[6]&255;if(n==0&&f[7]!=3)return false;
        for(int i=8+n;i<16;i++)if(f[i]!=0)return false;
        long checksum=0;for(int i=0;i<4;i++)checksum|=(long)(f[16+i]&255)<<(8*i);
        return checksum==crc(f,16);
    }
    public List<byte[]> frames(int type,String text){
        byte[] bytes=text.getBytes(StandardCharsets.UTF_8);
        if(type<1||type>4||bytes.length>192)throw new IllegalArgumentException("Message exceeds bridge limit");
        ArrayList<byte[]> result=new ArrayList<>();int off=0;
        do{
            int n=Math.min(8,bytes.length-off);byte[] f=new byte[20];f[0]=65;f[1]=90;f[2]=1;f[3]=(byte)type;
            f[4]=(byte)next;f[5]=(byte)(next>>>8);next=(next+1)&65535;f[6]=(byte)n;
            f[7]=(byte)((off==0?1:0)|(off+n==bytes.length?2:0));System.arraycopy(bytes,off,f,8,n);
            long crc=crc(f,16);for(int i=0;i<4;i++)f[16+i]=(byte)(crc>>>(8*i));result.add(f);off+=n;
        }while(off<bytes.length);
        return result;
    }
    public String receive(byte[] f) throws CharacterCodingException {
        if(!valid(f))throw new IllegalArgumentException("Invalid bridge frame");
        if(Arrays.equals(previous,f))return null;
        if((f[7]&1)!=0){message.reset();kind=f[3];expected=sequence(f);assembling=true;}
        if(!assembling||kind!=f[3]||expected!=sequence(f)||message.size()+(f[6]&255)>192)throw new IllegalArgumentException("Invalid bridge sequence");
        message.write(f,8,f[6]&255);expected=(expected+1)&65535;previous=f.clone();
        if((f[7]&2)==0)return null;
        assembling=false;
        return StandardCharsets.UTF_8.newDecoder().onMalformedInput(CodingErrorAction.REPORT).decode(ByteBuffer.wrap(message.toByteArray())).toString();
    }
    public int kind(){return kind;}
}
