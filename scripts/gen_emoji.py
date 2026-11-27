#!/usr/bin/env python3
"""Generate MIT-compatible src/emoji_data.h from official Unicode emoji-test.txt and CLDR zh.xml.

Data license: Unicode License v3 (https://www.unicode.org/license.txt), compatible with MIT.
Usage:
    python3 scripts/gen_emoji.py [emoji-test.txt] [zh.xml]
"""
import os
import re
import sys
import xml.etree.ElementTree as ET

EMOJI_TEST = sys.argv[1] if len(sys.argv) > 1 else "/tmp/cldr-emoji/emoji-test.txt"
CLDR_ZH    = sys.argv[2] if len(sys.argv) > 2 else "/tmp/cldr-emoji/zh.xml"
OUT_HEADER = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "src", "emoji_data.h")
MAX_EMOJI_VER = (15, 1)  # Widely supported by Noto Color Emoji across Linux distros

CURATED_COMMON = [
    ("😄", "大笑"), ("😂", "笑哭"), ("🤣", "笑得满地打滚"), ("😊", "微笑"),
    ("😍", "花痴"), ("🥰", "喜笑颜开"), ("😎", "墨镜笑脸"), ("🤔", "想一想"),
    ("😅", "苦笑"), ("😭", "放声大哭"), ("😤", "傲慢"), ("😱", "吓死了"),
    ("🥺", "恳求的脸"), ("🥳", "聚会笑脸"), ("🤯", "爆炸头"), ("😴", "睡着了"),
    ("👍", "拇指向上"), ("👌", "OK"), ("🙏", "双手合十"), ("👏", "鼓掌"),
    ("💪", "肌肉"), ("🤝", "握手"), ("👋", "挥手"), ("👀", "双眼"),
    ("🎉", "拉炮彩带"), ("🔥", "火焰"), ("✨", "闪亮"), ("❤️", "红心"),
    ("💯", "一百分"), ("✅", "勾号按钮"), ("❌", "叉号"), ("⚠️", "警告"),
    ("💡", "灯泡"), ("📌", "图钉"), ("🚀", "火箭"), ("🌿", "药草薄荷"),
    ("💻", "笔记本电脑"), ("📝", "备忘录"), ("🔍", "放大镜"), ("⚙️", "齿轮"),
    ("☕", "热饮咖啡"), ("🍵", "热茶"), ("🍺", "啤酒"), ("🎂", "生日蛋糕"),
    ("🐱", "猫脸"),
]

GROUP_MAP = {
    "Smileys & Emotion": "faces",
    "People & Body":     "people",
    "Animals & Nature":  "nature",
    "Food & Drink":      "food",
    "Travel & Places":   "travel",
    "Activities":        "activity",
    "Objects":           "objects",
    "Symbols":           "objects",
}

def load_cldr_zh(path: str) -> dict:
    names = {}
    tree = ET.parse(path)
    root = tree.getroot()
    for elem in root.findall(".//annotation"):
        cp = elem.attrib.get("cp", "")
        if not cp:
            continue
        if elem.attrib.get("type") == "tts":
            names[cp] = (elem.text or "").strip()
        elif cp not in names and elem.text:
            names[cp] = elem.text.split("|")[0].strip()
    return names

def c_escape(s: str) -> str:
    return s.replace("\\", "\\\\").replace('"', '\\"')

def main():
    zh_names = load_cldr_zh(CLDR_ZH)
    buckets = {k: [] for k in ["faces", "people", "nature", "food", "travel", "activity", "objects"]}
    seen = set()
    cur_group = None

    line_re = re.compile(r'^([0-9A-Fa-f ]+?)\s*;\s*fully-qualified\s*#\s*(\S+)\s+E(\d+)\.(\d+)\s+(.+)$')

    with open(EMOJI_TEST, encoding="utf-8") as f:
        for raw in f:
            line = raw.strip()
            if line.startswith("# group:"):
                cur_group = line.split(":", 1)[1].strip()
                continue
            if cur_group not in GROUP_MAP:
                continue
            m = line_re.match(line)
            if not m:
                continue
            cps_hex, emoji, maj, minor, en_name = m.groups()
            if (int(maj), int(minor)) > MAX_EMOJI_VER:
                continue
            cps = [int(h, 16) for h in cps_hex.split()]
            # Skip skin-tone variants and multi-person complex ZWJ sequences to keep palette crisp & browsable
            if any(0x1F3FB <= c <= 0x1F3FF for c in cps):
                continue
            if len(cps) > 4:
                continue
            if emoji in seen:
                continue
            seen.add(emoji)

            # Match CLDR Chinese name (try exact, then without FE0F)
            no_vs = emoji.replace("\ufe0f", "")
            desc = zh_names.get(emoji) or zh_names.get(no_vs) or en_name.strip()
            buckets[GROUP_MAP[cur_group]].append((emoji, desc))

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
        "/* Auto-generated from Unicode Emoji Data & CLDR zh annotations (Unicode License v3) */",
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
    print("TOTAL_CLDR_EMOJIS:", total)

if __name__ == "__main__":
    main()
