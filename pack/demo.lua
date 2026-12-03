-- demo.bat: type RUN *DEMO and answer 0 (no descriptive pauses); when the last
-- question (print the results?) comes up, answer 0 so the demo ends there.
-- The program waits for the keyboard when lamp 9 (lamp8) is steady and lamp 5
-- (lamp4, program running) is off.
local root = manager.machine.devices[":"]
local kbd_ready, running = root:output("lamp8"), root:output("lamp4")
local stage, since = 0, nil
_p6060_demo = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if stage == 0 and t >= 10 then
    stage = 1
    manager.machine.natkeyboard:post("run *demo\r0\r")
  elseif stage == 1 and t >= 60 then
    if kbd_ready:get() ~= 1 or running:get() ~= 0 then
      since = nil
    elseif not since then
      since = t
    elseif t - since >= 3 then
      stage = 2
      manager.machine.natkeyboard:post("0\r")
    end
  end
end)
