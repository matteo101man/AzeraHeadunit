// @category Azera
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import ghidra.program.model.symbol.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.data.*;
import ghidra.util.task.TaskMonitor;
import java.nio.file.*;
import java.util.*;
import com.google.gson.*;

public class ExportCeCorpus extends GhidraScript {
 private Gson gson=new GsonBuilder().setPrettyPrinting().create();
 private void write(Path p,Object v)throws Exception{Files.writeString(p,gson.toJson(v));}
 public void run() throws Exception {
  Path root=Paths.get(getScriptArgs()[0]);
  Path out=root.resolve("corpus").resolve(currentProgram.getName());Files.createDirectories(out);
  JsonObject ordinalMaps=JsonParser.parseString(Files.readString(root.resolve("ordinal-maps.json"))).getAsJsonObject();
  for(String dll:currentProgram.getExternalManager().getExternalLibraryNames()){
   JsonObject map=ordinalMaps.has(dll.toLowerCase())?ordinalMaps.getAsJsonObject(dll.toLowerCase()):null;
   if(map==null)continue;
   ExternalLocationIterator it=currentProgram.getExternalManager().getExternalLocations(dll);
   while(it.hasNext()){ExternalLocation loc=it.next();String label=loc.getLabel();
    if(label.startsWith("Ordinal_")){String ordinal=label.substring(8);if(map.has(ordinal))try{loc.setLocation(map.get(ordinal).getAsString(),loc.getAddress(),SourceType.USER_DEFINED);}catch(Exception ignored){}}
   }
  }
  JsonArray nameSeeds=JsonParser.parseString(Files.readString(root.resolve("seeds").resolve(currentProgram.getName()+".json"))).getAsJsonArray();
  for(JsonElement el:nameSeeds){JsonObject s=el.getAsJsonObject();Function f=getFunctionAt(toAddr(Long.decode(s.get("address").getAsString())));if(f!=null&&s.has("name")&&!s.get("name").isJsonNull())f.setName(s.get("name").getAsString(),SourceType.USER_DEFINED);}
  if(currentProgram.getName().equals("btNeoP.exe")){
   Function builder=getFunctionAt(toAddr(0x88b04));
   if(builder!=null){builder.replaceParameters(Function.FunctionUpdateType.DYNAMIC_STORAGE_ALL_PARAMS,true,SourceType.USER_DEFINED,
    new ParameterImpl("owner",new PointerDataType(),currentProgram),
    new ParameterImpl("mode",UnsignedIntegerDataType.dataType,currentProgram),
    new ParameterImpl("command",UnsignedIntegerDataType.dataType,currentProgram),
    new ParameterImpl("argument_count",UnsignedIntegerDataType.dataType,currentProgram));builder.setVarArgs(true);}
  }
  DecompInterface dec=new DecompInterface();DecompileOptions opt=new DecompileOptions();opt.grabFromProgram(currentProgram);dec.setOptions(opt);dec.openProgram(currentProgram);
  ArrayList<Map<String,Object>> index=new ArrayList<>();ArrayList<Map<String,Object>> failed=new ArrayList<>();ArrayList<String> warned=new ArrayList<>();
  AddressSet instructions=new AddressSet();int count=0;
  for(Function f:currentProgram.getFunctionManager().getFunctions(true)){
   monitor.checkCancelled();String addr=f.getEntryPoint().toString();
   Path folder=out.resolve("functions");Files.createDirectories(folder);
   Map<String,Object> item=new LinkedHashMap<>();item.put("address",addr);item.put("rva","0x"+Long.toHexString(f.getEntryPoint().subtract(currentProgram.getImageBase())));item.put("name",f.getName());item.put("signature",f.getSignature().toString());item.put("body_bytes",f.getBody().getNumAddresses());item.put("thunk",f.isThunk());
   TreeSet<String> callers=new TreeSet<>(),callees=new TreeSet<>();ArrayList<Map<String,String>> refs=new ArrayList<>(),entryRefs=new ArrayList<>();
   for(Reference r:getReferencesTo(f.getEntryPoint())){Function c=getFunctionContaining(r.getFromAddress());if(r.getReferenceType().isCall())callers.add((c==null?r.getFromAddress():c.getEntryPoint()).toString());Map<String,String> er=new LinkedHashMap<>();er.put("from",r.getFromAddress().toString());er.put("type",r.getReferenceType().toString());if(c!=null)er.put("containing_function",c.getEntryPoint().toString());entryRefs.add(er);}
   StringBuilder asm=new StringBuilder();int indirect=0;
   for(Instruction ins:currentProgram.getListing().getInstructions(f.getBody(),true)){
    instructions.addRange(ins.getMinAddress(),ins.getMaxAddress());asm.append(ins.getAddress()).append(" ").append(ins.toString()).append("\n");
    if(ins.getFlowType().isComputed()&&ins.getFlowType().isCall())indirect++;
    for(Reference r:ins.getReferencesFrom()){
     if(r.getReferenceType().isCall())callees.add(r.getToAddress().toString());
     if(r.getReferenceType().isData()){
      Map<String,String> v=new LinkedHashMap<>();v.put("from",ins.getAddress().toString());v.put("to",r.getToAddress().toString());
      Symbol sym=currentProgram.getSymbolTable().getPrimarySymbol(r.getToAddress());if(sym!=null)v.put("symbol",sym.getName());
      Data data=currentProgram.getListing().getDataAt(r.getToAddress());if(data!=null&&data.getValue()!=null)v.put("value",data.getValue().toString());
      refs.add(v);
     }
    }
   }
   item.put("callers",callers);item.put("entry_refs",entryRefs);item.put("callees",callees);item.put("unresolved_indirect_calls",indirect);item.put("data_refs",refs);
   DecompileResults result=dec.decompileFunction(f,60,monitor);String error=result.getErrorMessage();
   item.put("decompiled",result.decompileCompleted());item.put("warning",error);
   String code="/* Original "+currentProgram.getName()+" VA "+addr+"; "+f.getName()+". Decompiled approximation. */\n";
   if(result.decompileCompleted()&&result.getDecompiledFunction()!=null)code+=result.getDecompiledFunction().getC();
   else {code+="/* Decompilation failed: "+error+" */\n";failed.add(item);}
   boolean semanticWarning=code.contains("WARNING:")||code.contains("UNRECOVERED_JUMPTABLE");item.put("semantic_warning",semanticWarning);if(semanticWarning)warned.add(addr);
   Files.writeString(folder.resolve(addr+".c"),code);Files.writeString(folder.resolve(addr+".asm"),asm.toString());write(folder.resolve(addr+".json"),item);index.add(item);
   if(++count%250==0)println("Exported "+count+" functions from "+currentProgram.getName());
  }
  dec.dispose();write(out.resolve("index.json"),index);write(out.resolve("failures.json"),failed);
  ArrayList<Map<String,Object>> blocks=new ArrayList<>();long execBytes=0;AddressSet exec=new AddressSet();
  for(MemoryBlock b:currentProgram.getMemory().getBlocks())if(b.isExecute()){exec.addRange(b.getStart(),b.getEnd());execBytes+=b.getSize();}
  AddressSet gaps=exec.subtract(instructions);ArrayList<String> gapRanges=new ArrayList<>();for(AddressRange r:gaps.getAddressRanges())gapRanges.add(r.toString());
  JsonArray seeds=JsonParser.parseString(Files.readString(root.resolve("seeds").resolve(currentProgram.getName()+".json"))).getAsJsonArray();ArrayList<String> missingSeeds=new ArrayList<>();
  for(JsonElement el:seeds){JsonObject s=el.getAsJsonObject();if(s.get("in_executable_section").getAsBoolean()&&getFunctionAt(toAddr(Long.decode(s.get("address").getAsString())))==null)missingSeeds.add(s.get("address").getAsString());}
  Map<String,Object> coverage=new LinkedHashMap<>();coverage.put("program",currentProgram.getName());coverage.put("language",currentProgram.getLanguageID().toString());coverage.put("compiler",currentProgram.getCompilerSpec().getCompilerSpecID().toString());coverage.put("image_base",currentProgram.getImageBase().toString());coverage.put("functions",count);coverage.put("decompile_failures",failed.size());coverage.put("unwind_seeds",seeds.size());coverage.put("missing_unwind_seeds",missingSeeds);coverage.put("executable_section_bytes",execBytes);coverage.put("function_instruction_bytes",instructions.intersect(exec).getNumAddresses());coverage.put("uncovered_executable_ranges",gapRanges);coverage.put("coverage_note","Uncovered executable bytes include literal pools and padding; successful decompilation does not prove semantic correctness.");write(out.resolve("coverage.json"),coverage);
  ArrayList<Map<String,String>> symbols=new ArrayList<>();for(Symbol s:currentProgram.getSymbolTable().getAllSymbols(true)){Map<String,String> row=new LinkedHashMap<>();row.put("address",s.getAddress().toString());row.put("name",s.getName());row.put("type",s.getSymbolType().toString());symbols.add(row);}write(out.resolve("symbols.json"),symbols);
  write(out.resolve("semantic-warnings.json"),warned);
  println("CORPUS "+currentProgram.getName()+": functions="+count+" failed="+failed.size()+" missingSeeds="+missingSeeds.size()+" semanticWarnings="+warned.size());
 }
}
