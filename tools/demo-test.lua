-- demo-test.sh: run the pack's demo.lua (DEMO_LUA) and take a snapshot every 5 s until END seconds
dofile(os.getenv("DEMO_LUA"))
local nxt, stop = 6, tonumber(os.getenv("END") or "560")
_p6060_snap = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if t >= nxt then
    manager.machine.video:snapshot()
    nxt = nxt + 5
    if nxt > stop then manager.machine:exit() end
  end
end)
