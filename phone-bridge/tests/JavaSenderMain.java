import java.io.*;
import local.azera.bridge.FileSender;
import local.azera.bridge.BridgeWire;
public class JavaSenderMain {
    public static void main(String[] args) throws Exception {
        File source = new File(args[0]);
        boolean framed=args.length>1;BridgeWire wire=new BridgeWire();
        FileSender sender = new FileSender(source.getParentFile(), new FileSender.Listener() {
            public void send(String message) {
                if(framed)for(byte[] frame:wire.frames(3,message)){StringBuilder text=new StringBuilder();for(byte b:frame)text.append(String.format("%02X",b));System.out.println(text);}
                else System.out.println(message);System.out.flush();
            }
            public void status(String message, boolean busy) {
                if (!busy) { System.err.println(message); System.exit(message.equals("File verified and saved on the headunit.") ? 0 : 2); }
            }
        });
        sender.start(() -> new FileInputStream(source), source.getName());
        BufferedReader reader = new BufferedReader(new InputStreamReader(System.in)); String text;
        while ((text = reader.readLine()) != null) {
            if(framed){byte[] frame=new byte[20];for(int i=0;i<20;i++)frame[i]=(byte)Integer.parseInt(text.substring(i*2,i*2+2),16);String message=wire.receive(frame);if(message!=null)sender.receive(message);}
            else sender.receive(text);
        }
        sender.close();
    }
}
