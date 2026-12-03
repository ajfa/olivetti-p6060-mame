-- At P6060_BP_AT: breakpoints at firmware fetch B02B when L8 is one of P6060_BP_L8 (hex list);
-- each hit prints the 360 registers (words 0160-017F) to stdout. Exits at P6060_BP_END.
local t0 = tonumber(os.getenv("P6060_BP_AT") or "0")
local t1 = tonumber(os.getenv("P6060_BP_END") or "1e9")
local armed = false
local want = {}
for l8 in string.gmatch(os.getenv("P6060_BP_L8") or "", "%x+") do want[tonumber(l8, 16)] = true end
local cpu = manager.machine.devices[":maincpu"]
local sp = cpu.spaces["program"]
_p6060_bp = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if not armed and t >= t0 then
    armed = true
    cpu.debug:bpset(0xB02B, "", "")
    manager.machine.debugger.execution_state = "run"
  end
  if t >= t1 then manager.machine:exit() end
end)
_p6060_stop = emu.register_frame(function() end)
emu.add_machine_stop_notifier(function()
  for _, l in ipairs(manager.machine.debugger.consolelog) do print("CON " .. l) end
end)
-- poll: when stopped at the breakpoint, log and continue
_p6060_dbg = emu.register_periodic(function() end)
local function onstop()
  local st = cpu.state
  local l8 = (st["B8"].value << 8) | st["A8"].value
  if want[l8] then
    local s = string.format("%.6f L8=%04X", manager.machine.time:as_double(), l8)
    for r = 0, 15 do s = s .. string.format(" R%d=%04X%04X", r, sp:read_u16(0x160 + 2*r), sp:read_u16(0x161 + 2*r)) end
    print(s)
  end
  manager.machine.debugger.execution_state = "run"
end
emu.register_periodic(function()
  if armed and manager.machine.debugger.execution_state == "stop" then onstop() end
end)
