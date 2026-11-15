// Test adapter only; AirPlayResourceState itself is compiled without edits.
import io.github.shaonialife.carptocar.airplay.AirPlayResourceState
private fun json(v: Any?): String = when(v) {
 null -> "null"
 is String -> "\""+v.replace("\\","\\\\").replace("\"","\\\"").replace("\n","\\n").replace("\r","\\r").replace("\t","\\t")+"\""
 is Map<*,*> -> v.entries.joinToString(",","{","}"){json(it.key.toString())+":"+json(it.value)}
 is List<*> -> v.joinToString(",","[","]"){json(it)}
 is Number, is Boolean -> v.toString()
 else -> error("Unsupported value")
}
fun main(){
 val state=AirPlayResourceState()
 generateSequence(::readLine).forEach { line ->
  val a=line.split(' ')
  when(a[0]){
   "reset" -> state.initialize(null)
   "claim" -> check(state.acquireScreen(false){true})
   "apply","init" -> {
    require(a.size==8)
    val r=linkedMapOf<String,Any?>("resourceID" to 1,"transferType" to a[1].toInt())
    listOf("transferPriority","takeConstraint","borrowConstraint","unborrowConstraint").forEachIndexed { i,k -> if(a[i+2]!="-")r[k]=a[i+2].toInt() }
    if(a[6]!="-")r["borrowID"]=String(a[6].chunked(2).map{it.toInt(16).toByte()}.toByteArray(),Charsets.UTF_8)
    require(a[7]=="end")
    val p=mapOf("resources" to listOf(r))
    if(a[0]=="init")state.initialize(p) else state.applyCarChange(p)
   }
   else -> error("Unknown operation")
  }
  println(json(state.command()))
 }
}
