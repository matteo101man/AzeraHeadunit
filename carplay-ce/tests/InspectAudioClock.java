// Read-only metadata export from the existing Ghidra audio project.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import com.google.gson.*;
import java.nio.file.*;
import java.security.MessageDigest;
public class InspectAudioClock extends GhidraScript {
 private String hash(byte[] bytes)throws Exception{StringBuilder s=new StringBuilder();for(byte b:MessageDigest.getInstance("SHA-256").digest(bytes))s.append(String.format("%02x",b&255));return s.toString();}
 public void run()throws Exception{
  JsonObject report=new JsonObject();report.addProperty("readOnlyProject",true);report.addProperty("language",currentProgram.getLanguageID().toString());report.addProperty("compiler",currentProgram.getCompilerSpec().getCompilerSpecID().toString());report.addProperty("imageBase",currentProgram.getImageBase().toString());report.addProperty("driverSHA256",hash(Files.readAllBytes(Paths.get(getScriptArgs()[1]))));JsonArray functions=new JsonArray();DecompInterface decompiler=new DecompInterface();decompiler.openProgram(currentProgram);
  String[] addresses={"c08737b0","c0878ca0"},labels={"SetPlaybackPitchQ15","ConfigureAudioSerialPort"};
  for(int i=0;i<addresses.length;i++){
   Function f=getFunctionAt(toAddr(addresses[i]));if(f==null)throw new Exception("Missing original function "+addresses[i]);DecompileResults d=decompiler.decompileFunction(f,30,monitor);if(!d.decompileCompleted())throw new Exception(d.getErrorMessage());JsonObject value=new JsonObject();value.addProperty("address",addresses[i]);value.addProperty("label",labels[i]);value.addProperty("originalName",f.getName());value.addProperty("bodyBytes",f.getBody().getNumAddresses());value.addProperty("decompileCompleted",true);value.addProperty("decompilationSHA256",hash(d.getDecompiledFunction().getC().getBytes("UTF-8")));functions.add(value);
  }
  decompiler.dispose();report.add("functions",functions);Files.writeString(Paths.get(getScriptArgs()[0]),new GsonBuilder().setPrettyPrinting().create().toJson(report));println("Read-only audio clock metadata exported");
 }
}
