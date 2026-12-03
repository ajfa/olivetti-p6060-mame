-- Starts an instruction trace of :maincpu into trace.tr (needs -debug -debugger none)
print("trace.lua loaded, debugger=" .. tostring(manager.machine.debugger))
manager.machine.debugger:command("trace trace.tr,maincpu,noloop,{tracelog \"L%d D=%02X \",lev,di}")
print("trace command sent")
