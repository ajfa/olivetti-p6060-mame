-- Log writes to the program-space words in P6060_WP (hex list) with L8 and the value; armed at P6060_BP_AT
local t0 = tonumber(os.getenv("P6060_BP_AT") or "0")
local armed = false
_p6060_wp = emu.register_periodic(function()
  if not armed and manager.machine.time:as_double() >= t0 then
    armed = true
    for w in string.gmatch(os.getenv("P6060_WP") or "", "%x+") do
      manager.machine.debugger:command('wpset ' .. w .. ',1,w,1,{logerror "WP ' .. w .. ' L%d L8=%02X%02X PC=%04X data=%04X\n",lev,b8,a8,pc,wpdata;g}')
    end
    manager.machine.debugger:command('g')
  end
end)
