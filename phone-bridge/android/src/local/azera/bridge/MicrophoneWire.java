package local.azera.bridge;
/** PCM16 mono 16kHz, one 20ms frame per headunit freshness credit. */
public final class MicrophoneWire {
    public static final int SAMPLES=320, FRAME_BYTES=672;
    public static final class Request {
        public final long epoch,ticket;public final int source;
        Request(long epoch,long ticket,int source){this.epoch=epoch;this.ticket=ticket;this.source=source;}
    }
    public static long u32(byte[] p,int at){return (p[at]&255L)|((p[at+1]&255L)<<8)|((p[at+2]&255L)<<16)|((p[at+3]&255L)<<24);}
    private static void put(byte[] p,int at,long n){for(int i=0;i<4;i++)p[at+i]=(byte)(n>>(8*i));}
    public static Request request(byte[] p){
        if(p==null||p.length!=16||p[0]!='A'||p[1]!='Z'||p[2]!='Q'||p[3]!='1')throw new IllegalArgumentException("Invalid microphone credit");
        long epoch=u32(p,4),ticket=u32(p,8),source=u32(p,12);
        if(epoch==0||ticket==0||(source!=2&&source!=3))throw new IllegalArgumentException("Invalid microphone source/session");
        return new Request(epoch,ticket,(int)source);
    }
    public static byte[] frame(Request request,long sequence,short[] pcm){
        if(request==null||sequence<1||sequence>0xffffffffL||pcm==null||pcm.length!=SAMPLES)throw new IllegalArgumentException("Invalid microphone frame");
        byte[] p=new byte[FRAME_BYTES];p[0]='A';p[1]='Z';p[2]='M';p[3]='1';
        put(p,4,request.source);put(p,8,request.epoch);put(p,12,sequence);put(p,16,request.ticket);put(p,20,SAMPLES);put(p,24,16000);put(p,28,SAMPLES*2);
        for(int i=0;i<SAMPLES;i++){p[32+i*2]=(byte)pcm[i];p[33+i*2]=(byte)(pcm[i]>>8);}return p;
    }
    private MicrophoneWire(){}
}
