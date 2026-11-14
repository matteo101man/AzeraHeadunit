// @category Azera
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.SourceType;
import java.nio.file.*;
import com.google.gson.*;

public class RepairCeFunctions extends GhidraScript {
 public void run()throws Exception{
  Path root=Paths.get(getScriptArgs()[0]);JsonArray seeds=JsonParser.parseString(Files.readString(root.resolve("seeds").resolve(currentProgram.getName()+".json"))).getAsJsonArray();int fixed=0,unresolved=0;
  for(JsonElement el:seeds){JsonObject s=el.getAsJsonObject();if(!s.get("in_executable_section").getAsBoolean())continue;
   Address a=toAddr(Long.decode(s.get("address").getAsString()));if(getFunctionAt(a)!=null)continue;
   long length=s.get("length").getAsLong();if(length<=0){unresolved++;continue;}
   AddressSet body=new AddressSet(a,a.add(length-1));
   java.util.ArrayList<Function> overlap=new java.util.ArrayList<>();java.util.Iterator<Function> fit=currentProgram.getFunctionManager().getFunctionsOverlapping(body);while(fit.hasNext())overlap.add(fit.next());
   boolean valid=true;for(Function f:overlap){AddressSet rest=new AddressSet(f.getBody());rest.delete(body);if(rest.isEmpty()||!rest.contains(f.getEntryPoint())){valid=false;break;}}
   if(!valid){println("Unresolved overlapping entry "+a);unresolved++;continue;}
   for(Function f:overlap){AddressSet rest=new AddressSet(f.getBody());rest.delete(body);f.setBody(rest);}
   if(getInstructionAt(a)==null)disassemble(a);
   try{Function f=currentProgram.getFunctionManager().createFunction(null,a,body,SourceType.USER_DEFINED);if(f!=null)fixed++;}catch(Exception e){println("Repair failed "+a+": "+e.getMessage());unresolved++;}
  }
  println("Unwind boundary repairs="+fixed+" unresolved="+unresolved);
 }
}
