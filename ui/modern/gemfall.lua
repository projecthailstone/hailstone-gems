-- Use the pack's dialog so its palette, scale, placement and context menu stay in sync.
local hud = dofile("lib/hud.lua")
local gem = hs.UI.plugins.Get("gems")
if not gem then return end
local shown, draw, close = gem.shown, gem.drawBoard, gem.closeBoard
local options = {
  shown = true,
  keepTitle = true,
  size = function() return 376, 500 end,
  resizable = { 324, 420 },
  place = function(w, h, dw, dh) return (w - dw) / 2, (h - dh) / 2 end,
  onClose = close,
}
local function body(_, _, _, _, scale)
  draw(scale)
end

ui.window("Gemfall", function()
  if not shown() then return end
  hud.Dialog("Gemfall", "Gemfall", options, body)
end)
