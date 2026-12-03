-- (P6060_TRACE_COND: debugger condition for the breakpoint, default 1)
-- Start an instruction trace into trace.tr when the CPU reaches P6060_TRACE_PC (hex) after
-- P6060_TRACE_AFTER seconds; stop it P6060_TRACE_LEN seconds later (default 0.05)
local pc = os.getenv("P6060_TRACE_PC") or "A9C0"
local after = tonumber(os.getenv("P6060_TRACE_AFTER") or "0")
local len = tonumber(os.getenv("P6060_TRACE_LEN") or "0.05")
local state = 0
local t1 = nil
_p6060_tbp = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if state == 0 and t >= after then
    state = 1
    local fmt = 'L%d D=%02X L8=%02X%02X REQ=%X '
    local cond = os.getenv("P6060_TRACE_COND") or "1"
    manager.machine.debugger:command('bp ' .. pc .. ',' .. cond .. ',{trace trace.tr,maincpu,noloop,{tracelog "' .. fmt .. '",lev,di,b8,a8,req};bpclear;g}')
    manager.machine.debugger:command('g')
  elseif state == 1 then
    local tr = io.open("trace.tr", "r")
    if tr then
      tr:close()
      t1 = t + len
      state = 2
    end
  elseif state == 2 and t >= t1 then
    manager.machine.debugger:command('trace off,maincpu')
    state = 3
  end
end)
