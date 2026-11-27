#!/usr/bin/env python3
"""Generate comprehensive, Chinese-labeled src/emoji_data.h from local Rime OpenCC emoji.txt."""
import os
import unicodedata
from collections import OrderedDict

OPENCC_EMOJI = os.path.expanduser("~/.local/share/fcitx5/rime/opencc/emoji.txt")
OUT_HEADER = os.path.expanduser("~/projects/mint-toolbox/src/emoji_data.h")

CURATED_COMMON = [
    ("😄", "开心大笑"), ("😂", "笑哭"), ("🤣", "笑到打滚"), ("😊", "微笑"),
    ("😍", "花痴喜欢"), ("🥰", "暖心爱意"), ("😎", "墨镜酷"), ("🤔", "思考"),
    ("😅", "尴尬汗"), ("😭", "大哭"), ("😤", "傲娇生气"), ("😱", "震惊"),
    ("🥺", "委屈巴巴"), ("🥳", "派对狂欢"), ("🤯", "脑洞炸裂"), ("😴", "睡觉"),
    ("👍", "点赞"), ("👌", "OK"), ("🙏", "感谢拜托"), ("👏", "鼓掌"),
    ("💪", "加油肌肉"), ("🤝", "握手合作"), ("👋", "挥手"), ("👀", "围观"),
    ("🎉", "庆祝拉花"), ("🔥", "火热"), ("✨", "闪亮"), ("❤️", "红心"),
    ("💯", "满分"), ("✅", "已完成"), ("❌", "叉号错误"), ("⚠️", "警告注意"),
    ("💡", "灵感想法"), ("📌", "图钉标记"), ("🚀", "火箭起飞"), ("🌿", "薄荷绿叶"),
    ("💻", "笔记本电脑"), ("📝", "备忘录"), ("🔍", "搜索"), ("⚙️", "设置"),
    ("☕", "咖啡"), ("🍵", "绿茶"), ("🍺", "啤酒"), ("🎂", "生日蛋糕"),
    ("🐱", "小猫"),
]

def is_pure_emoji(tok: str) -> bool:
    if not tok or len(tok) > 16:
        return False
    # Exclude ASCII / plain currency / CJK / box drawing / Greek / Cyrillic
    first = ord(tok[0])
    if first < 0x203C:
        return False
    if 0x2000 <= first <= 0x218F and first not in (0x203C, 0x2049, 0x2122, 0x2139):
        return False
    if 0x2E80 <= first <= 0xAFFF or 0xFF00 <= first <= 0xFFFF:
        return False
    # Regional indicator flags (keep country flags only if 2 RIs; skip single RI)
    if 0x1F1E6 <= first <= 0x1F1FF:
        return False  # keep flags separate or skip clutter of 250 flags
    # Skin-tone modified duplicates (keep base yellow/neutral to avoid 5x spam)
    for ch in tok:
        cp = ord(ch)
        if 0x1F3FB <= cp <= 0x1F3FF:
            return False
    # Must contain at least one emoji-range codepoint
    for ch in tok:
        cp = ord(ch)
        if (0x1F300 <= cp <= 0x1FAFF) or (0x2600 <= cp <= 0x27BF) or cp in (0x231A, 0x231B, 0x23F0, 0x23F3, 0x2B50, 0x2B55):
            return True
    return False

def classify_emoji(tok: str) -> str:
    cp = ord(tok[0])
    # Smileys, Faces, Hearts, Emotions
    if (0x1F600 <= cp <= 0x1F64F) or (0x1F910 <= cp <= 0x1F92F) or (0x1F970 <= cp <= 0x1F97A) \
       or (0x1FAE0 <= cp <= 0x1FAE8) or (0x1F48B <= cp <= 0x1F4AF) \
       or cp in (0x2764, 0x2763, 0x1F5A4, 0x1F90D, 0x1F90E, 0x1F9E1, 0x1FA75, 0x1FA76, 0x1FA77,
                 0x1F479, 0x1F47A, 0x1F47B, 0x1F47D, 0x1F47E, 0x1F47F, 0x1F480, 0x1F4A9, 0x1F916,
                 0x1F63A, 0x1F63B, 0x1F63C, 0x1F63D, 0x1F63E, 0x1F63F, 0x1F640, 0x1F648, 0x1F649, 0x1F64A):
        return "faces"
    # Hands, Gestures, Body, People, Clothing
    if (0x1F440 <= cp <= 0x1F48A) or (0x1F574 <= cp <= 0x1F596) or (0x1F645 <= cp <= 0x1F64F) \
       or (0x1F90C <= cp <= 0x1F90F) or (0x1F918 <= cp <= 0x1F91F) or (0x1F930 <= cp <= 0x1F93F) \
       or (0x1F9B0 <= cp <= 0x1F9DF) or (0x1FAF0 <= cp <= 0x1FAF8) or (0x1F451 <= cp <= 0x1F463) \
       or (0x1F97B <= cp <= 0x1F97F) or (0x1F9E2 <= cp <= 0x1F9E6) \
       or cp in (0x270A, 0x270B, 0x270C, 0x270D, 0x261D, 0x1F3C3, 0x1F3C4, 0x1F3CA, 0x1F6B4, 0x1F6B6):
        return "people"
    # Animals, Plants, Nature, Weather
    if (0x1F400 <= cp <= 0x1F43F) or (0x1F300 <= cp <= 0x1F344) or (0x1F980 <= cp <= 0x1F9AE) \
       or (0x1FAB0 <= cp <= 0x1FABF) or (0x1F54A == cp) or (0x1F577 <= cp <= 0x1F578) \
       or cp in (0x2600, 0x2601, 0x2602, 0x2603, 0x2604, 0x2614, 0x2618, 0x26A1, 0x2744, 0x2B50, 0x1F525, 0x1F4A7, 0x1F30A):
        return "nature"
    # Food & Drink
    if (0x1F345 <= cp <= 0x1F37F) or (0x1F950 <= cp <= 0x1F96F) or (0x1F9C0 <= cp <= 0x1F9CB) \
       or (0x1FAD0 <= cp <= 0x1FADF) or cp in (0x2615, 0x1F32D, 0x1F32E, 0x1F32F, 0x1F330):
        return "food"
    # Travel, Places, Vehicles
    if (0x1F680 <= cp <= 0x1F6FF) or (0x1F3D4 <= cp <= 0x1F3F0) or (0x1F5FA <= cp <= 0x1F5FF) \
       or (0x1F9ED <= cp <= 0x1F9F3) or (0x1F6D0 <= cp <= 0x1F6DF) \
       or cp in (0x26F0, 0x26F2, 0x26F3, 0x26F5, 0x26FA, 0x26FD, 0x2708, 0x1F309, 0x1F30D, 0x1F30E, 0x1F30F, 0x1F310):
        return "travel"
    # Activities, Sports, Games, Music, Celebrations
    if (0x1F380 <= cp <= 0x1F3D3) or (0x1F3F8 <= cp <= 0x1F3FF) or (0x1F93A <= cp <= 0x1F94F) \
       or (0x1F9E7 <= cp <= 0x1F9FF) or (0x1FA80 <= cp <= 0x1FA88) \
       or cp in (0x26BD, 0x26BE, 0x26F8, 0x265F, 0x2660, 0x2663, 0x2665, 0x2666, 0x1F004, 0x1F0CF):
        return "activity"
    # Objects, Tech, Office, Symbols
    return "objects"

def c_escape(s: str) -> str:
    return s.replace("\\", "\\\\").replace('"', '\\"')

def main():
    cn_map = OrderedDict()
    with open(OPENCC_EMOJI, encoding="utf-8") as f:
        for line in f:
            parts = line.strip().split("\t")
            if len(parts) < 2:
                continue
            word = parts[0]
            tokens = parts[1].split()
            for tok in tokens[1:]:
                if not is_pure_emoji(tok):
                    continue
                # Prefer concise 2-4 char Chinese name if already mapped to 1 char
                if tok not in cn_map or (len(cn_map[tok]) == 1 and 2 <= len(word) <= 6):
                    cn_map[tok] = word

    buckets = {
        "faces": [],
        "people": [],
        "nature": [],
        "food": [],
        "travel": [],
        "activity": [],
        "objects": [],
    }
    for tok, desc in cn_map.items():
        b = classify_emoji(tok)
        buckets[b].append((tok, desc))

    cat_meta = [
        ("EMOJI_COMMON",   "常用",   CURATED_COMMON),
        ("EMOJI_FACES",    "表情",   buckets["faces"]),
        ("EMOJI_PEOPLE",   "人物",   buckets["people"]),
        ("EMOJI_NATURE",   "动植物", buckets["nature"]),
        ("EMOJI_FOOD",     "美食",   buckets["food"]),
        ("EMOJI_TRAVEL",   "出行",   buckets["travel"]),
        ("EMOJI_ACTIVITY", "活动",   buckets["activity"]),
        ("EMOJI_OBJECTS",  "物品",   buckets["objects"]),
    ]

    lines = [
        "#ifndef MINT_TOOLBOX_EMOJI_DATA_H",
        "#define MINT_TOOLBOX_EMOJI_DATA_H",
        "",
        "/* Auto-generated from oh-my-rime opencc/emoji.txt */",
        "",
    ]
    total = 0
    for arr_name, cn_name, items in cat_meta:
        total += len(items)
        lines.append(f"static const ToolItem {arr_name}[] = {{")
        for i in range(0, len(items), 4):
            chunk = ", ".join(f'{{"{c_escape(t)}", "{c_escape(d)}"}}' for t, d in items[i:i+4])
            lines.append(f"    {chunk},")
        lines.append("};")
        lines.append("")

    lines.append("static const SubCategory EMOJI_CATS[] = {")
    for arr_name, cn_name, _ in cat_meta:
        lines.append(f'    {{"{cn_name}", {arr_name}, (int)(sizeof({arr_name})/sizeof({arr_name}[0]))}},')
    lines.append("};")
    lines.append("")
    lines.append("#endif /* MINT_TOOLBOX_EMOJI_DATA_H */")

    with open(OUT_HEADER, "w", encoding="utf-8") as out:
        out.write("\n".join(lines) + "\n")

    for arr_name, cn_name, items in cat_meta:
        print(f"  {cn_name:4s} ({arr_name}): {len(items)}")
    print("TOTAL_EMOJI_ENTRIES:", total)

if __name__ == "__main__":
    main()
