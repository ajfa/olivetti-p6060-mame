-- Like trace_at.lua, but logs more registers (A2 B2 A5 B5 A11 B11 A14 DI)
local t0 = tonumber(os.getenv("P6060_TRACE_AT") or "0")
local started = false
_p6060_per = emu.register_periodic(function()
  if not started and manager.machine.time:as_double() >= t0 then
    started = true
    manager.machine.debugger:command("trace trace.tr,maincpu,noloop,{tracelog \"L%d D=%02X 2=%02X%02X 5=%02X%02X 11=%02X%02X A14=%02X \",lev,di,b2,a2,b5,a5,b11,a11,a14}")
  end
end)
