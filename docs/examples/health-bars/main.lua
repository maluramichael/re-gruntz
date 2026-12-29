-- Example mod of re-gruntz: the health of every Grunt over its head (docs/modding.md).

local FULL = 20
local MINE, OTHERS = 0x30D030, 0xE04020
local shown = true

local function show_health()
    if not shown then return end
    for i = 1, grunt.count() do
        local id = grunt.id(i)
        if grunt.alive(id) then
            local color = grunt.mine(id) and MINE or OTHERS
            ui.grunt_bar(id, grunt.health(id), FULL, color)
            ui.grunt_text(id, tostring(grunt.health(id)))
        end
    end
end

engine.register_handler("on_tick", show_health)

engine.register_handler("on_key", function(key)
    if key == "B" then shown = not shown end
end)

engine.register_handler("on_grunt_died", function(id, cause)
    if grunt.mine(id) then ui.notice("You lost a Grunt: " .. cause, 3000) end
end)
