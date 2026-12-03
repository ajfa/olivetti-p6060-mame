-- When emulated time passes P6060_DUMP_AT seconds, write program-space words
-- 0000-BFFF (big endian) to mem.bin and exit
local t0 = tonumber(os.getenv("P6060_DUMP_AT") or "0")
local done = false
_p6060_dump = emu.register_periodic(function()
  if not done and manager.machine.time:as_double() >= t0 then
    done = true
    local sp = manager.machine.devices[":maincpu"].spaces["program"]
    local f = io.open("mem.bin", "wb")
    for a = 0, 0xbfff do
      local w = sp:read_u16(a)
      f:write(string.char(w >> 8, w & 0xff))
    end
    f:close()
    manager.machine:exit()
  end
end)
