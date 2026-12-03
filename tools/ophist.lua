-- Type P6060_NAT ("|" = Enter) at P6060_NAT_AT; from P6060_OP_AT seconds log every 360 opcode
-- the firmware dispatches (B02C, B2 = opcode) with the microregister L8 (360 PC, words)
local t0 = tonumber(os.getenv("P6060_OP_AT") or "0")
local tk = tonumber(os.getenv("P6060_NAT_AT") or "8")
local text = (os.getenv("P6060_NAT") or ""):gsub("|", "\r")
local armed, typed = false, false
_p6060_op = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if not typed and t >= tk then
    typed = true
    manager.machine.natkeyboard:post(text)
  end
  if not armed and t >= t0 then
    armed = true
    manager.machine.debugger:command('bp B02C,lev==4,{logerror "OP %02X %02X%02X\n",b2,b8,a8;g}')
    manager.machine.debugger:command('g')
  end
end)
