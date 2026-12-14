-- Shown when the game files have not been copied to the memory card yet.
local text = [[
Kingdom Rush - game data not found

This is only the engine. The game itself comes from your own
Kingdom Rush APK / XAPK (Android version 6.4.18).

1. On a PC run:  python kr_extract.py  <your .xapk or .apk files>
2. Copy the KingdomRush folder it creates to  ux0:data/
   so that this file exists:
   ux0:data/KingdomRush/game/lovegame/main.lua
3. Start Kingdom Rush again.

Press START or touch the screen to exit.
]]

function love.load()
  love.graphics.setBackgroundColor(32, 24, 16)
  font = love.graphics.newFont(20)
end

function love.draw()
  love.graphics.setFont(font)
  love.graphics.setColor(255, 230, 180)
  love.graphics.printf(text, 40, 60, 880, "left")
end

function love.keypressed() love.event.quit() end
function love.gamepadpressed() love.event.quit() end
function love.touchpressed() love.event.quit() end
function love.mousepressed() love.event.quit() end
