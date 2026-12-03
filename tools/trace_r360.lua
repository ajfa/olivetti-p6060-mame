-- Trace with interpreted PC (L8) and the 360 registers R0-R15 (words 0160-017F), from P6060_TRACE_AT
local t0 = tonumber(os.getenv("P6060_TRACE_AT") or "0")
local started = false
_p6060_per = emu.register_periodic(function()
  if not started and manager.machine.time:as_double() >= t0 then
    started = true
    local fmt, args = "L%d L8=%02X%02X", "lev,b8,a8"
    for r = 0, 15 do
      fmt = fmt .. string.format(" R%d=%%04X%%04X", r)
      args = args .. string.format(",w@%X,w@%X", 0x160 + 2*r, 0x161 + 2*r)
    end
    manager.machine.debugger:command("trace trace.tr,maincpu,noloop,{tracelog \"" .. fmt .. " \"," .. args .. "}")
  end
end)
