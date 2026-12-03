-- At P6060_PEEK_AT seconds log program-space words listed in P6060_PEEK (hex word addresses) via the debugger
local t0 = tonumber(os.getenv("P6060_PEEK_AT") or "0")
local done = false
_p6060_pk = emu.register_periodic(function()
  if not done and manager.machine.time:as_double() >= t0 then
    done = true
    for w in string.gmatch(os.getenv("P6060_PEEK") or "", "%x+") do
      manager.machine.debugger:command('logerror "PEEK ' .. w .. '=%04X\n",w@' .. w)
    end
  end
end)
