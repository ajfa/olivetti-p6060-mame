-- Snapshot every P6060_SNAP_STEP s (default 0.1) from P6060_SNAP_AT to P6060_SNAP_END, then exit
local t0 = tonumber(os.getenv("P6060_SNAP_AT") or "0")
local t1 = tonumber(os.getenv("P6060_SNAP_END") or "0")
local st = tonumber(os.getenv("P6060_SNAP_STEP") or "0.1")
local nxt = t0
_p6060_ss = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if t >= nxt then
    manager.machine.video:snapshot()
    nxt = nxt + st
    if nxt > t1 then manager.machine:exit() end
  end
end)
