-- At P6060_SNAP_AT seconds save a PNG of the screen (snap/) and exit
local t0 = tonumber(os.getenv("P6060_SNAP_AT") or "5")
local done = false
_p6060_snap = emu.register_periodic(function()
  if not done and manager.machine.time:as_double() >= t0 then
    done = true
    manager.machine.video:snapshot()
    manager.machine:exit()
  end
end)
