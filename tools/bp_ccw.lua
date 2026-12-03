-- Log every SIO (firmware AA03, level 4) with the interpreted PC and the 4 CCW words that
-- L10 points to (L10 holds the CCW word address on entry). Armed at P6060_BP_AT seconds.
local t0 = tonumber(os.getenv("P6060_BP_AT") or "0")
local armed = false
_p6060_bpc = emu.register_periodic(function()
  if not armed and manager.machine.time:as_double() >= t0 then
    armed = true
    local fmt = 'SIO L8=%02X%02X CCW=%04X %04X %04X %04X'
    local args = 'b8,a8,w@((b10<<8)|a10),w@(((b10<<8)|a10)+1),w@(((b10<<8)|a10)+2),w@(((b10<<8)|a10)+3)'
    manager.machine.debugger:command('bp AA03,lev==4,{logerror "' .. fmt .. '\\n",' .. args .. ';g}')
    manager.machine.debugger:command('g')
  end
end)
