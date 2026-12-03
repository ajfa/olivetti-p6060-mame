-- Log a mark in error.log each time the interpreter fetches at one of P6060_BP_L8 (hex words),
-- so the hits line up with the device log. Armed at P6060_BP_AT seconds.
local t0 = tonumber(os.getenv("P6060_BP_AT") or "0")
local armed = false
_p6060_bpm = emu.register_periodic(function()
  if not armed and manager.machine.time:as_double() >= t0 then
    armed = true
    for l8 in string.gmatch(os.getenv("P6060_BP_L8") or "", "%x+") do
      local v = tonumber(l8, 16)
      manager.machine.debugger:command(string.format(
        "bp B02B,(lev==4)&&(b8==%x)&&(a8==%x),{logerror \"MARK L8=%s R12=%%04X 2869=%%04X\\n\",w@179,w@1434;g}",
        v >> 8, v & 0xff, l8))
    end
    manager.machine.debugger:command("g")
  end
end)
