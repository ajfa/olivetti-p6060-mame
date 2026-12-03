-- Trace L8, R3, R4, R12, R13 and memory words given in P6060_TRACE_W (hex word list), from P6060_TRACE_AT
local t0 = tonumber(os.getenv("P6060_TRACE_AT") or "0")
local started = false
_p6060_per = emu.register_periodic(function()
  if not started and manager.machine.time:as_double() >= t0 then
    started = true
    local fmt, args = "L%d L8=%02X%02X R3=%04X%04X R4=%04X%04X R12=%04X R13=%04X", "lev,b8,a8,w@166,w@167,w@168,w@169,w@179,w@17B"
    for w in string.gmatch(os.getenv("P6060_TRACE_W") or "", "%x+") do
      fmt = fmt .. " [" .. w .. "]=%04X"
      args = args .. ",w@" .. w
    end
    manager.machine.debugger:command("trace trace.tr,maincpu,noloop,{tracelog \"" .. fmt .. " \"," .. args .. "}")
  end
end)
