package local.azera.bridge;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;

/** Authenticated channel payload: digital music only, never a mic source. */
final class MusicWire {
    static final int MAGIC=0x314c5a41,HEADER=36,START=1,PCM=2,STOP=3,STATUS=4,TEXT=5,DIGITAL=1;
    static final class Message {
        int kind,frames,flags;long epoch,sequence,position;byte[] payload;
    }
    static Message parse(byte[] packet){
        if(packet.length<HEADER||packet.length>32768)throw new IllegalArgumentException("Invalid music message size");
        ByteBuffer in=ByteBuffer.wrap(packet).order(ByteOrder.LITTLE_ENDIAN);if(in.getInt()!=MAGIC)throw new IllegalArgumentException("Invalid music protocol");
        Message m=new Message();m.kind=in.getInt();m.epoch=in.getInt()&0xffffffffL;m.sequence=in.getInt()&0xffffffffL;m.position=in.getInt()&0xffffffffL;m.frames=in.getInt();int rate=in.getInt();m.flags=in.getInt();int n=in.getInt();
        if(m.epoch==0||m.position>86400000L||n<0||n!=packet.length-HEADER)throw new IllegalArgumentException("Invalid music epoch/position/length");
        if(m.kind==START){if(m.sequence!=0||m.frames!=0||rate!=16000||m.flags!=DIGITAL||n!=0)throw new IllegalArgumentException("Only digital 16 kHz mono music is accepted");}
        else if(m.kind==PCM){if(m.sequence==0||m.frames<1||m.frames>16000||rate!=16000||m.flags!=DIGITAL||n!=m.frames*2)throw new IllegalArgumentException("Invalid digital music PCM");}
        else if(m.kind==STOP){if(m.sequence==0||m.frames!=0||rate!=16000||m.flags!=DIGITAL||n!=0)throw new IllegalArgumentException("Invalid music stop");}
        else throw new IllegalArgumentException("Unexpected inbound music command");
        m.payload=Arrays.copyOfRange(packet,HEADER,packet.length);return m;
    }
    static byte[] response(int kind,long epoch,long sequence,long position,int flags,String value){
        byte[] text=value.getBytes(StandardCharsets.UTF_8);if(text.length>2048)throw new IllegalArgumentException("Music text too long");
        return ByteBuffer.allocate(HEADER+text.length).order(ByteOrder.LITTLE_ENDIAN).putInt(MAGIC).putInt(kind).putInt((int)epoch).putInt((int)sequence).putInt((int)position).putInt(0).putInt(0).putInt(flags).putInt(text.length).put(text).array();
    }
}
