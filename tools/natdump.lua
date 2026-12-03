-- Type P6060_NAT ("|" = Enter) at P6060_NAT_AT; at P6060_DUMP_AT write program words 0000-BFFF to mem.bin and exit
local tk = tonumber(os.getenv("P6060_NAT_AT") or "8")
local td = tonumber(os.getenv("P6060_DUMP_AT") or "30")
local text = (os.getenv("P6060_NAT") or ""):gsub("|", "\r")
local typed, done = false, false
_p6060_nd = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if not typed and t >= tk then
    typed = true
    manager.machine.natkeyboard:post(text)
  end
  if not done and t >= td then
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
