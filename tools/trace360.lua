-- Type P6060_NAT ("|" = Enter) at P6060_NAT_AT; from P6060_OP_AT log each 360 instruction:
-- opcode (B2), L8 (360 PC after the first halfword, words) and R0-R15 (words 0160-017F)
local t0 = tonumber(os.getenv("P6060_OP_AT") or "0")
local tk = tonumber(os.getenv("P6060_NAT_AT") or "8")
local text = (os.getenv("P6060_NAT") or ""):gsub("|", "\r")
local armed, typed = false, false
_p6060_t3 = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if not typed and t >= tk then
    typed = true
    manager.machine.natkeyboard:post(text)
  end
  if not armed and t >= t0 then
    armed = true
    local fmt, args = "I %02X %02X%02X", "b2,b8,a8"
    for r = 0, 15 do
      fmt = fmt .. " %04X%04X"
      args = args .. string.format(",w@%X,w@%X", 0x160 + 2 * r, 0x161 + 2 * r)
    end
    for w in string.gmatch(os.getenv("P6060_TRACE_W") or "", "%x+") do
      fmt = fmt .. " [" .. w .. "]=%04X"
      args = args .. ",w@" .. w
    end
    manager.machine.debugger:command('bp B02C,lev==4,{logerror "' .. fmt .. '\n",' .. args .. ';g}')
    manager.machine.debugger:command('g')
  end
end)
