-- encoding: utf-8
-- mint-toolbox Rime Lua processor
-- 1. Intercepts clicking or selecting the toolbox entry -> launches mint-toolbox without committing label text
-- 2. Intercepts Pause signal key when /tmp/mint-toolbox-result.txt exists -> native engine:commit_text()
-- 3. Auto-closes open toolbox on Esc or when the user resumes typing normal keys

local kRejected = 0
local kAccepted = 1
local kNoop     = 2

local RESULT_FILE = "/tmp/mint-toolbox-result.txt"
local PID_FILE    = "/tmp/mint-toolbox.pid"

local MODIFIER_KEYS = {
    [0xffe1] = true, [0xffe2] = true, -- Shift L/R
    [0xffe3] = true, [0xffe4] = true, -- Control L/R
    [0xffe5] = true, [0xffe6] = true, -- Caps / ShiftLock
    [0xffe7] = true, [0xffe8] = true, -- Meta L/R
    [0xffe9] = true, [0xffea] = true, -- Alt L/R
    [0xffeb] = true, [0xffec] = true, -- Super L/R
}

local function file_exists(path)
    local f = io.open(path, "r")
    if f then
        f:close()
        return true
    end
    return false
end

local function resolve_toolbox_bin(env)
    if env._mt_bin and #env._mt_bin > 0 then
        return env._mt_bin
    end
    local home = os.getenv("HOME")
    if home and #home > 0 then
        local local_bin = home .. "/.local/bin/mint-toolbox"
        if file_exists(local_bin) then
            return local_bin
        end
    end
    return "mint-toolbox"
end

local function is_toolbox_cand(cand, label)
    if not cand then return false end
    if cand.type == "mint_toolbox" or cand.comment == label then
        return true
    end
    local ok, genuine = pcall(function() return cand:get_genuine() end)
    if ok and genuine and (genuine.type == "mint_toolbox" or genuine.comment == label) then
        return true
    end
    return false
end

local function read_and_remove(path)
    local f = io.open(path, "rb")
    if not f then return nil end
    local content = f:read("*a")
    f:close()
    os.remove(path)
    return content
end

local function launch_toolbox(env)
    os.remove(RESULT_FILE)
    local bin = resolve_toolbox_bin(env)
    os.execute(string.format('"%s" >/dev/null 2>&1 &', bin))
end

local function close_toolbox_if_running()
    local f = io.open(PID_FILE, "r")
    if not f then return false end
    local pid_str = f:read("*l")
    f:close()
    os.remove(PID_FILE)
    local pid = tonumber(pid_str)
    if pid and pid > 1 then
        local rc = os.execute("kill -0 " .. tostring(pid) .. " 2>/dev/null")
        if rc == true or rc == 0 then
            os.execute("kill -TERM " .. tostring(pid) .. " 2>/dev/null")
            return true
        end
    end
    return false
end

local M = {}

function M.init(env)
    local cfg = env.engine.schema.config
    env._mt_trigger = cfg:get_string("mint_toolbox/trigger") or "/"
    env._mt_label   = cfg:get_string("mint_toolbox/label") or "🧰 打开薄荷工具箱"
    env._mt_bin     = cfg:get_string("mint_toolbox/bin") or ""

    local ctx = env.engine.context
    env._mt_commit_conn = ctx.commit_notifier:connect(function(c)
        if c.input ~= env._mt_trigger then return end
        if c:get_commit_text() ~= "" then return end
        local cand = c:get_selected_candidate()
        if not cand and c.composition and not c.composition:empty() then
            cand = c.composition:back():get_selected_candidate()
        end
        if is_toolbox_cand(cand, env._mt_label) then
            launch_toolbox(env)
        end
    end)
end

function M.fini(env)
    if env._mt_commit_conn then
        env._mt_commit_conn:disconnect()
        env._mt_commit_conn = nil
    end
end

function M.func(key, env)
    if key:release() then
        return kNoop
    end

    local ctx = env.engine.context

    -- Pause (0xff13): commit text written by mint-toolbox natively via Rime
    if key.keycode == 0xff13 then
        local text = read_and_remove(RESULT_FILE)
        if text and #text > 0 then
            env.engine:commit_text(text)
            return kAccepted
        end
        return kNoop
    end

    -- Space / Enter on the toolbox candidate
    if (key.keycode == 0x20 or key.keycode == 0xff0d)
        and ctx:is_composing()
        and ctx.input == env._mt_trigger then
        local cand = ctx:get_selected_candidate()
        if is_toolbox_cand(cand, env._mt_label) then
            ctx:clear()
            launch_toolbox(env)
            return kAccepted
        end
    end

    -- Escape closes open toolbox
    if key.keycode == 0xff1b and not ctx:is_composing() then
        if close_toolbox_if_running() then
            return kAccepted
        end
        return kNoop
    end

    -- Resuming normal typing automatically dismisses open toolbox
    if not MODIFIER_KEYS[key.keycode] then
        close_toolbox_if_running()
    end

    return kNoop
end

return M
