-- At P6060_DASM_AT: disassemble P6060_DASM_RANGES ("start,len;start,len" hex) into dasm.txt, exit
local t0 = tonumber(os.getenv("P6060_DASM_AT") or "0")
local done = false
_p6060_da = emu.register_periodic(function()
  if not done and manager.machine.time:as_double() >= t0 then
    done = true
    local i = 0
    for s, n in string.gmatch(os.getenv("P6060_DASM_RANGES") or "8000,10", "(%x+),(%x+)") do
      manager.machine.debugger:command(string.format("dasm dasm%d.txt,%s,%s,0", i, s, n))
      i = i + 1
    end
    manager.machine:exit()
  end
end)
