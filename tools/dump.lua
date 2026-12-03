-- At exit, dump bytes 0x00-0x3f and words around 0x80 of program space to dump.txt
_p6060_stop = emu.add_machine_stop_notifier(function()
  local sp = manager.machine.devices[":maincpu"].spaces["program"]
  local f = io.open("dump.txt", "w")
  for base = 0, 0x1ff, 16 do
    local line = string.format("%02X:", base)
    for i = 0, 15 do
      local a = base + i
      local w = sp:read_u16(a >> 1)
      local b = (a & 1) == 0 and (w >> 8) or (w & 0xff)
      line = line .. string.format(" %02X", b)
    end
    f:write(line .. "\n")
  end
  local cpu = manager.machine.devices[":maincpu"]
  local s = ""
  for _, n in ipairs({"LEV","REQ","DI"}) do s = s .. n .. "=" .. tostring(cpu.state[n]) .. " " end
  for i = 0, 15 do s = s .. string.format("L%d=%s%s ", i, tostring(cpu.state["B"..i]), tostring(cpu.state["A"..i])) end
  f:write(s .. "\n")
  f:close()
end)
