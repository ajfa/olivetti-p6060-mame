-- Type P6060_NAT through MAME's natural keyboard at P6060_NAT_AT seconds ("|" = Enter),
-- and snapshot every P6060_SNAP_STEP s from P6060_SNAP_AT to P6060_SNAP_END, then exit
local tk = tonumber(os.getenv("P6060_NAT_AT") or "8")
local text = (os.getenv("P6060_NAT") or ""):gsub("|", "\r")
local t0 = tonumber(os.getenv("P6060_SNAP_AT") or "0")
local t1 = tonumber(os.getenv("P6060_SNAP_END") or "0")
local st = tonumber(os.getenv("P6060_SNAP_STEP") or "0.5")
local typed = false
local nxt = t0
_p6060_nat = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if not typed and t >= tk then
    typed = true
    manager.machine.natkeyboard:post(text)
  end
  if t >= nxt then
    manager.machine.video:snapshot()
    nxt = nxt + st
    if nxt > t1 then manager.machine:exit() end
  end
end)
