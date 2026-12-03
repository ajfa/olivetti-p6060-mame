-- Type P6060_NAT ("|" = Enter) at P6060_NAT_AT; from P6060_OP_AT, when the firmware dispatches 360 opcode
-- P6060_OP (hex) the P6060_OPN-th time, save RAM words 0000-7FFF to memop.bin
local t0 = tonumber(os.getenv("P6060_OP_AT") or "0")
local tk = tonumber(os.getenv("P6060_NAT_AT") or "8")
local text = (os.getenv("P6060_NAT") or ""):gsub("|", "\r")
local op = os.getenv("P6060_OP") or "FB"
local cnt = os.getenv("P6060_OPN") or "1"
local armed, typed = false, false
_p6060_da = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if not typed and t >= tk then
    typed = true
    manager.machine.natkeyboard:post(text)
  end
  if not armed and t >= t0 then
    armed = true
    manager.machine.debugger:command('bp B02C,lev==4 && b2==' .. op .. (os.getenv('P6060_OPB8') and (' && b8==' .. os.getenv('P6060_OPB8')) or '') .. ',{logerror "SAVED L8=%02X%02X\n",b8,a8;save memop.bin,0,8000;bpclear;g}')
    manager.machine.debugger:command('g')
  end
end)
