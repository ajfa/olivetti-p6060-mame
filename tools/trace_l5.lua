-- Starts an instruction trace into trace.tr once emulated time passes P6060_TRACE_AT seconds
local t0 = tonumber(os.getenv("P6060_TRACE_AT") or "0")
local started = false
_p6060_per = emu.register_periodic(function()
  if not started and manager.machine.time:as_double() >= t0 then
    started = true
    manager.machine.debugger:command("trace trace.tr,maincpu,noloop,{tracelog \"L%d D=%02X L5=%02X%02X \",lev,di,b5,a5}")
  end
end)
