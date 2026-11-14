// @category Azera
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.lang.Register;
import java.io.*;
import java.nio.file.*;
import java.math.BigInteger;
import com.google.gson.*;

public class SeedCeFunctions extends GhidraScript {
 public void run() throws Exception {
  Path root=Paths.get(getScriptArgs()[0]);
  JsonArray seeds=JsonParser.parseString(Files.readString(root.resolve("seeds").resolve(currentProgram.getName()+".json"))).getAsJsonArray();
  int made=0,failed=0;
  Register tmode=currentProgram.getRegister("TMode");
  for(JsonElement el:seeds){
   monitor.checkCancelled();JsonObject s=el.getAsJsonObject();
   if(!s.get("in_executable_section").getAsBoolean())continue;
   Address a=toAddr(Long.decode(s.get("address").getAsString()));
   try {
    if(getInstructionAt(a)==null){
     if(tmode!=null)currentProgram.getProgramContext().setValue(tmode,a,a, s.get("thumb").getAsBoolean()?BigInteger.ONE:BigInteger.ZERO);
     disassemble(a);
    }
    if(getFunctionAt(a)==null){if(createFunction(a,null)!=null)made++;else failed++;}
    if(s.has("name")&&!s.get("name").isJsonNull()&&getFunctionAt(a)!=null)
     getFunctionAt(a).setName(s.get("name").getAsString(),SourceType.USER_DEFINED);
   }catch(Exception e){failed++;println("Seed failure "+a+": "+e.getMessage());}
  }
  JsonObject inputs=JsonParser.parseString(Files.readString(root.resolve("inputs").resolve(currentProgram.getName()+".json"))).getAsJsonObject();
  for(JsonElement el:inputs.getAsJsonArray("imports")){
   JsonObject i=el.getAsJsonObject();if(i.get("name").isJsonNull())continue;
   Address a=toAddr(Long.decode(i.get("iat").getAsString()));
   String name=i.get("name").getAsString();
   try{createLabel(a,"CE_"+name.replaceAll("[^A-Za-z0-9_]","_"),true,SourceType.USER_DEFINED);}catch(Exception ignored){}
  }
  println("CE unwind seeds="+seeds.size()+" made="+made+" failed="+failed);
 }
}
