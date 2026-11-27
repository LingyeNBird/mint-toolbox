-- encoding: utf-8
-- mint-toolbox Rime Lua processor (v1.1)
-- 1. Intercepts clicking or selecting the toolbox entry -> launches mint-toolbox without committing label text
-- 2. Intercepts Pause signal key when /tmp/mint-toolbox-result.txt exists -> native engine:commit_text()
-- 3. Proxies keyboard input (both Chinese via Rime composing & English/ASCII) into mint-toolbox
--    when /tmp/mint-toolbox.input is active (search bar or add-phrase mode), with ZERO leakage to host app
-- 4. Auto-closes open toolbox on Esc or when resuming normal typing outside input mode

local kRejected = 0
local kAccepted = 1
local kNoop     = 2

local RESULT_FILE       = "/tmp/mint-toolbox-result.txt"
local PID_FILE          = "/tmp/mint-toolbox.pid"
local INPUT_MODE_FILE   = "/tmp/mint-toolbox.input"
local INPUT_EVENTS_FILE = "/tmp/mint-toolbox.events"

local MODIFIER_KEYS = {
    [0xffe1] = true, [0xffe2] = true, -- Shift L/R
    [0xffe3] = true, [0xffe4] = true, -- Control L/R
    [0xffe5] = true, [0xffe6] = true, -- Caps / ShiftLock
    [0xffe7] = true, [0xffe8] = true, -- Meta L/R
    [0xffe9] = true, [0xffea] = true, -- Alt L/R
    [0xffeb] = true, [0xffec] = true, -- Super L/R
}

local CN_PUNCT = {
    [","] = "，", ["."] = "。", ["?"] = "？", ["!"] = "！",
    [":"] = "：", [";"] = "；", ["("] = "（", [")"] = "）",
}

local function file_exists(path)
    local f = io.open(path, "r")
    if f then
        f:close()
        return true
    end
    return false
end

local function read_first_line(path)
    local f = io.open(path, "r")
    if not f then return nil end
    local line = f:read("*l")
    f:close()
    return line
end

local function emit_event(line)
    local f = io.open(INPUT_EVENTS_FILE, "a")
    if not f then return end
    f:write(line .. "\n")
    f:close()
end

local function get_active_input_mode()
    if not file_exists(PID_FILE) then return nil end
    return read_first_line(INPUT_MODE_FILE)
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
    os.remove(INPUT_MODE_FILE)
    os.remove(INPUT_EVENTS_FILE)
    local bin = resolve_toolbox_bin(env)
    os.execute(string.format('"%s" >/dev/null 2>&1 &', bin))
end

local function close_toolbox_if_running()
    local f = io.open(PID_FILE, "r")
    if not f then return false end
    local pid_str = f:read("*l")
    f:close()
    os.remove(PID_FILE)
    os.remove(INPUT_MODE_FILE)
    os.remove(INPUT_EVENTS_FILE)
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
    env._mt_last_preedit = ""

    local ctx = env.engine.context

    -- Mouse click on the toolbox candidate entry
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

    -- Live-stream Rime composing preedit into toolbox input box while in search/phrase mode
    env._mt_update_conn = ctx.update_notifier:connect(function(c)
        local mode = get_active_input_mode()
        if not mode then
            env._mt_last_preedit = ""
            return
        end
        local cur = c:is_composing() and (c.input or "") or ""
        if cur ~= env._mt_last_preedit then
            env._mt_last_preedit = cur
            if #cur > 0 then
                emit_event("PREEDIT\t" .. cur)
            else
                emit_event("PREEDIT")
            end
        end
    end)
end

function M.fini(env)
    if env._mt_commit_conn then
        env._mt_commit_conn:disconnect()
        env._mt_commit_conn = nil
    end
    if env._mt_update_conn then
        env._mt_update_conn:disconnect()
        env._mt_update_conn = nil
    end
end

function M.func(key, env)
    if key:release() then
        return kNoop
    end

    local ctx = env.engine.context
    local kc  = key.keycode

    -- 1. Pause (0xff13): commit chosen item from toolbox directly to host app
    if kc == 0xff13 then
        local text = read_and_remove(RESULT_FILE)
        if text and #text > 0 then
            env.engine:commit_text(text)
            return kAccepted
        end
        return kNoop
    end

    -- 2. Rime-proxied input mode (search / add phrase)
    local input_mode = get_active_input_mode()
    if input_mode then
        if MODIFIER_KEYS[kc] then
            return kNoop
        end
        if key:ctrl() or key:alt() or key:super() then
            return kAccepted
        end

        if ctx:is_composing() then
            -- Space commits highlighted Rime candidate into toolbox (not host app)
            if kc == 0x20 then
                local cand = ctx:get_selected_candidate()
                local txt = (cand and cand.text and #cand.text > 0) and cand.text or ctx:get_commit_text()
                if txt and #txt > 0 then
                    emit_event("TEXT\t" .. txt)
                end
                ctx:clear()
                return kAccepted
            end

            -- Return commits raw English/pinyin input into toolbox
            if kc == 0xff0d then
                if ctx.input and #ctx.input > 0 then
                    emit_event("TEXT\t" .. ctx.input)
                end
                ctx:clear()
                return kAccepted
            end

            -- Number keys 1-9 select candidate on current page into toolbox
            if kc >= 0x31 and kc <= 0x39 then
                local seg = ctx.composition and (not ctx.composition:empty()) and ctx.composition:back() or nil
                local menu = seg and seg.menu or nil
                if menu then
                    local page_size = env.engine.schema.page_size or 8
                    local sel_idx = seg.selected_index or 0
                    local page_no = math.floor(sel_idx / page_size)
                    local target = page_no * page_size + (kc - 0x31)
                    local cand = menu:get_candidate_at(target)
                    if cand and cand.text and #cand.text > 0 then
                        emit_event("TEXT\t" .. cand.text)
                        ctx:clear()
                        return kAccepted
                    end
                end
                return kAccepted
            end

            -- Escape cancels current Rime composition first
            if kc == 0xff1b then
                ctx:clear()
                emit_event("PREEDIT")
                return kAccepted
            end

            -- Let Rime handle a-z, BackSpace, paging (-/=), cursor arrows while composing
            return kNoop
        else
            -- Idle in input mode
            if kc == 0xff1b then
                emit_event("ESC")
                return kAccepted
            end
            if kc == 0xff08 then
                emit_event("BS")
                return kAccepted
            end
            if kc == 0xff0d then
                emit_event("ENTER")
                return kAccepted
            end
            if kc == 0xff09 then
                emit_event("TAB")
                return kAccepted
            end
            if kc == 0x20 then
                emit_event("TEXT\t ")
                return kAccepted
            end

            local is_ascii = ctx:get_option("ascii_mode")
            -- In Chinese mode, lowercase a-z starts Rime composing (supports Chinese + English via melt_eng)
            if not is_ascii and kc >= 0x61 and kc <= 0x7a then
                return kNoop
            end

            -- Printable ASCII (in English mode, or digits/uppercase/punctuation in Chinese mode)
            if kc >= 0x21 and kc <= 0x7e then
                local ch = string.char(kc)
                if not is_ascii and input_mode ~= "search" and CN_PUNCT[ch] then
                    ch = CN_PUNCT[ch]
                end
                emit_event("TEXT\t" .. ch)
                return kAccepted
            end

            return kAccepted
        end
    end

    -- 3. Normal mode: Space / Enter on the toolbox candidate
    if (kc == 0x20 or kc == 0xff0d)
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
    if kc == 0xff1b and not ctx:is_composing() then
        if close_toolbox_if_running() then
            return kAccepted
        end
        return kNoop
    end

    -- Resuming normal typing automatically dismisses open toolbox
    if not MODIFIER_KEYS[kc] then
        close_toolbox_if_running()
    end

    return kNoop
end

return M
