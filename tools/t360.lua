-- 360 test bench: at P6060_T360_AT load P6060_T360_HEX at byte address P6060_T360_ORG,
-- make the interpreter fetch from there (L8), run P6060_T360_RUN seconds, then print
-- R0-R15 and P6060_T360_DUMP ("start,len" bytes, hex) and exit.
local t0 = tonumber(os.getenv("P6060_T360_AT") or "10")
local run = tonumber(os.getenv("P6060_T360_RUN") or "0.5")
local org = tonumber(os.getenv("P6060_T360_ORG") or "8000", 16)
local hex = os.getenv("P6060_T360_HEX") or ""
local dstart, dlen = string.match(os.getenv("P6060_T360_DUMP") or "8000,40", "(%x+),(%x+)")
dstart = tonumber(dstart, 16); dlen = tonumber(dlen, 16)
local cpu = manager.machine.devices[":maincpu"]
local sp = cpu.spaces["program"]
local function wbyte(a, v)
  local w = sp:read_u16(a >> 1)
  if a & 1 == 0 then w = (w & 0x00ff) | (v << 8) else w = (w & 0xff00) | v end
  sp:write_u16(a >> 1, w)
end
local function rbyte(a)
  local w = sp:read_u16(a >> 1)
  if a & 1 == 0 then return w >> 8 else return w & 0xff end
end
local state = 0
local tend = 0
_p6060_t360 = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if state == 0 and t >= t0 then
    state = 1
    for i = 0, #hex / 2 - 1 do
      wbyte(org + i, tonumber(string.sub(hex, 2 * i + 1, 2 * i + 2), 16))
    end
    local w = org >> 1
    manager.machine.debugger:command(string.format("bp B02B,lev==4,{b8=%x;a8=%x;bpclear;g}", w >> 8, w & 0xff))
    if os.getenv("P6060_T360_TRACE") then
      if os.getenv("P6060_T360_TRACE") == "lm" then
        manager.machine.debugger:command('trace trace.tr,maincpu,noloop,{tracelog "L%d D=%02X W01=%04X W03=%04X C=%04X%04X%04X%04X B11=%02X A11=%02X B10=%02X A10=%02X ",lev,di,w@1,w@3,w@54,w@55,w@56,w@57,b11,a11,b10,a10}')
      else
        manager.machine.debugger:command('trace trace.tr,maincpu,noloop,{tracelog "L%d D=%02X L8=%02X%02X ",lev,di,b8,a8}')
      end
    end
    manager.machine.debugger:command("g")
    tend = t + run
  elseif state == 1 and t >= tend then
    local s = "REGS"
    for r = 0, 15 do s = s .. string.format(" %08X", (sp:read_u16(0x160 + 2 * r) << 16) | sp:read_u16(0x161 + 2 * r)) end
    print(s)
    local d = "DUMP "
    for i = 0, dlen - 1 do d = d .. string.format("%02x", rbyte(dstart + i)) end
    print(d)
    manager.machine:exit()
  end
end)
