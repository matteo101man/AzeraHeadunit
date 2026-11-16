package local.azera.bridge;
import android.content.Context;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.UUID;
import java.util.function.BooleanSupplier;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** Only the pinned APK asset is extracted, into app-private model storage. */
final class MusicModel {
    static final String NAME="vosk-model-small-en-us-0.15";
    static final String SHA="30f26242c4eb449f948e42cb302dd7a686cb29a3423a8367f99ff41780942498";
    private static void cleanup(File file,File root) throws IOException {
        if(!file.getCanonicalPath().startsWith(root.getCanonicalPath()+File.separator))throw new IOException("Model cleanup escaped staging directory");
        if(file.isDirectory()){File[] children=file.listFiles();if(children==null)throw new IOException("Cannot inspect model staging");for(File child:children)cleanup(child,root);}
        if(!file.delete())throw new IOException("Cannot retire model staging file");
    }
    static File install(Context context,BooleanSupplier canceled) throws Exception {
        File root=new File(context.getFilesDir(),"music-models");if(!root.isDirectory()&&!root.mkdirs())throw new IOException("Cannot create model directory");
        File target=new File(root,NAME),marker=new File(target,".azera-sha256");
        if(target.isDirectory()){
            try(FileInputStream in=new FileInputStream(marker)){byte[] value=new byte[64];if(in.read(value)==64&&SHA.equals(new String(value,StandardCharsets.US_ASCII))&&new File(target,"am/final.mdl").isFile())return target;}
            throw new IOException("Installed music model is incomplete; clear this app's model storage before reinstalling");
        }
        File stage=new File(root,"install-"+UUID.randomUUID());if(!stage.mkdir())throw new IOException("Cannot create model staging");
        try {
            // Verify the asset before exposing extracted weights to native code.
            MessageDigest hash=MessageDigest.getInstance("SHA-256");byte[] buffer=new byte[32768];
            try(InputStream in=context.getAssets().open("music-model.zip")){int n;while((n=in.read(buffer))!=-1){if(canceled.getAsBoolean())throw new InterruptedIOException("Model installation canceled");hash.update(buffer,0,n);}}
            StringBuilder digest=new StringBuilder();for(byte b:hash.digest())digest.append(String.format("%02x",b&255));if(!SHA.equals(digest.toString()))throw new IOException("Music model integrity check failed");
            long total=0;int entries=0;
            try(ZipInputStream zip=new ZipInputStream(context.getAssets().open("music-model.zip"))){ZipEntry entry;
                while((entry=zip.getNextEntry())!=null){
                    if(++entries>2048||canceled.getAsBoolean())throw new IOException("Model installation canceled or oversized");
                    String name=entry.getName();if(!name.startsWith(NAME+"/")||name.contains("\\")||name.length()>512)throw new IOException("Unexpected model archive path");
                    File out=new File(stage,name);if(!out.getCanonicalPath().startsWith(stage.getCanonicalPath()+File.separator+NAME+File.separator)){
                        if(entry.isDirectory()&&out.getCanonicalPath().equals(new File(stage,NAME).getCanonicalPath())){if(!out.mkdirs())throw new IOException("Cannot create model root");continue;}
                        throw new IOException("Model archive escaped staging");
                    }
                    if(entry.isDirectory()){if(!out.isDirectory()&&!out.mkdirs())throw new IOException("Cannot create model folder");continue;}
                    File parent=out.getParentFile();if(!parent.isDirectory()&&!parent.mkdirs())throw new IOException("Cannot create model folder");
                    try(FileOutputStream file=new FileOutputStream(out)){int n;while((n=zip.read(buffer))!=-1){total+=n;if(total>150L*1024*1024||canceled.getAsBoolean())throw new IOException("Model installation canceled or oversized");file.write(buffer,0,n);}file.getFD().sync();}
                }
            }
            File prepared=new File(stage,NAME);if(!new File(prepared,"am/final.mdl").isFile())throw new IOException("Model weights missing");
            try(FileOutputStream file=new FileOutputStream(new File(prepared,".azera-sha256"))){file.write(SHA.getBytes(StandardCharsets.US_ASCII));file.getFD().sync();}
            if(!prepared.renameTo(target))throw new IOException("Cannot publish music model");if(!stage.delete())throw new IOException("Cannot retire empty model staging");return target;
        } catch(Exception error){
            File[] children=stage.listFiles();if(children!=null)for(File child:children)try{cleanup(child,stage);}catch(IOException ignored){}
            stage.delete();throw error;
        }
    }
}
