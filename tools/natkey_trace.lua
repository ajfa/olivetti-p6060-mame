-- natkey.lua + trace_from_bp.lua in one script (MAME runs only one autoboot script)
local tk = tonumber(os.getenv("P6060_NAT_AT") or "8")
local text = (os.getenv("P6060_NAT") or ""):gsub("|", "\r")
local typed = false
_p6060_nt = emu.register_periodic(function()
  if not typed and manager.machine.time:as_double() >= tk then
    typed = true
    manager.machine.natkeyboard:post(text)
  end
end)
dofile(os.getenv("P6060_TOOLS") .. "/trace_from_bp.lua")
