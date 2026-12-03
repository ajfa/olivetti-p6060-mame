-- Trace with L8 and microregisters L2 L7 L9 L10 L11 L12 A14 DI, from P6060_TRACE_AT
local t0 = tonumber(os.getenv("P6060_TRACE_AT") or "0")
local started = false
_p6060_per = emu.register_periodic(function()
  if not started and manager.machine.time:as_double() >= t0 then
    started = true
    manager.machine.debugger:command("trace trace.tr,maincpu,noloop,{tracelog \"L%d L8=%02X%02X D=%02X 2=%02X%02X 7=%02X%02X 9=%02X%02X 10=%02X%02X 11=%02X%02X 12=%02X%02X 14=%02X \",lev,b8,a8,di,b2,a2,b7,a7,b9,a9,b10,a10,b11,a11,b12,a12,a14}")
  end
end)
