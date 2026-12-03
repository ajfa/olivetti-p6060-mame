-- t360.lua plus periodic snapshots (P6060_SNAP_AT/END/STEP)
dofile(os.getenv("P6060_TOOLS") .. "/t360.lua")
local t0 = tonumber(os.getenv("P6060_SNAP_AT") or "0")
local t1 = tonumber(os.getenv("P6060_SNAP_END") or "0")
local st = tonumber(os.getenv("P6060_SNAP_STEP") or "0.1")
local nxt = t0
_p6060_ss2 = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if t >= nxt and nxt <= t1 then
    manager.machine.video:snapshot()
    nxt = nxt + st
  end
end)
