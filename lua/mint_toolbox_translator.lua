-- encoding: utf-8
-- mint-toolbox Rime Lua translator
-- Displays the toolbox entry at position #1 when typing the configured trigger (default: "/").
-- Continuing to type (e.g., /rq, /fh) passes through untouched to preserve existing Rime features.

local M = {}

function M.init(env)
    local cfg = env.engine.schema.config
    env._mt_trigger = cfg:get_string("mint_toolbox/trigger") or "/"
    env._mt_label   = cfg:get_string("mint_toolbox/label") or "🧰 打开薄荷工具箱"
end

function M.func(input, seg, env)
    local trigger = env._mt_trigger or "/"
    if input == trigger and seg.start == 0 then
        local cand = Candidate("mint_toolbox", seg.start, seg._end, "", env._mt_label or "🧰 打开薄荷工具箱")
        cand.quality = 1000
        yield(cand)
    end
end

return M
