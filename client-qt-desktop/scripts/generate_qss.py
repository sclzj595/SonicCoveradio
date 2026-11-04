#!/usr/bin/env python3
"""
SonicCoveradio QSS 令牌替换器 + 结构同步验证器

QSS 源文件包含 {{radius.xxx}} 模板占位符。Qt 端由 ThemeManager::loadQss()
在运行时替换为实际 px 值（单一真相源：tokens.scss.json）。

本脚本用于：
  - --generate: 将 QSS 输出为最终文件（替换令牌），供 CMake 构建使用
  - --check:   验证 dark/light 双主题文件结构同步

用法：
    cd client-qt-desktop
    python scripts/generate_qss.py --check    # CI: 验证结构同步
    python scripts/generate_qss.py --generate # 生成最终 QSS 到 build/res/
"""

import json
import os
import re
import sys
from collections import OrderedDict

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_DIR = os.path.dirname(SCRIPT_DIR)
THEME_DIR = os.path.join(PROJECT_DIR, "res", "theme")
TOKENS_PATH = os.path.join(THEME_DIR, "tokens.scss.json")


def load_radius_tokens() -> dict:
    """从 tokens.scss.json 加载 {{radius.xxx}} → px 值映射"""
    if not os.path.exists(TOKENS_PATH):
        print(f"错误: 令牌文件不存在: {TOKENS_PATH}", file=sys.stderr)
        return {}
    with open(TOKENS_PATH, "r", encoding="utf-8") as f:
        raw = json.load(f)
    radius = raw.get("radius", {})
    return {f"{{{{radius.{k}}}}}": v for k, v in radius.items()}


def replace_in_content(content: str, tokens: dict) -> tuple:
    """替换 content 中的令牌，返回 (新内容, 替换次数)"""
    total = 0
    for placeholder, value in tokens.items():
        count = content.count(placeholder)
        if count > 0:
            total += count
            content = content.replace(placeholder, value)
    return content, total


def generate_qss(tokens: dict, output_dir: str):
    """生成最终 QSS 文件到 output_dir"""
    os.makedirs(output_dir, exist_ok=True)
    files = ["theme-dark.qss", "theme-light.qss"]
    grand_total = 0
    for fname in files:
        src = os.path.join(THEME_DIR, fname)
        dst = os.path.join(output_dir, fname)
        with open(src, "r", encoding="utf-8") as f:
            content = f.read()
        new_content, count = replace_in_content(content, tokens)
        grand_total += count
        with open(dst, "w", encoding="utf-8", newline="\n") as f:
            f.write(new_content)
        print(f"  ✓ {fname}: {count} 处令牌替换 → {dst}")
    print(f"\n总计 {grand_total} 处令牌替换完成。")


def parse_qss(path: str) -> "OrderedDict[str, list[tuple[str, str]]]":
    """解析 QSS 文件为 {selector: [(prop, val), ...]}"""
    with open(path, "r", encoding="utf-8") as f:
        content = f.read()
    content = re.sub(r'/\*.*?\*/', '', content, flags=re.DOTALL)
    blocks = OrderedDict()
    cur_sel, cur_props = None, []
    for line in content.splitlines():
        s = line.strip()
        if not s: continue
        if '{' in s:
            if cur_sel is not None and cur_props:
                blocks[cur_sel] = cur_props
            parts = s.split('{', 1)
            cur_sel = parts[0].strip()
            cur_props = []
            inline = parts[1].strip()
            if inline:
                if inline.endswith('}'): inline = inline[:-1].strip()
                for decl in inline.split(';'):
                    decl = decl.strip()
                    if ':' in decl:
                        pv = decl.split(':', 1)
                        cur_props.append((pv[0].strip(), pv[1].strip()))
            continue
        if s == '}':
            if cur_sel is not None and cur_props:
                blocks[cur_sel] = cur_props
            cur_sel, cur_props = None, []
            continue
        if cur_sel is not None and ':' in s:
            parts = s.split(':', 1)
            cur_props.append((parts[0].strip(), parts[1].rstrip(';').strip()))
    if cur_sel is not None and cur_props:
        blocks[cur_sel] = cur_props
    return blocks


def check_sync(dark_path: str, light_path: str) -> bool:
    """验证两文件结构同步，返回是否通过"""
    dark = parse_qss(dark_path)
    light = parse_qss(light_path)
    print(f"dark 选择器: {len(dark)}, light 选择器: {len(light)}")
    issues = []
    only_dark = sorted(set(dark.keys()) - set(light.keys()))
    only_light = sorted(set(light.keys()) - set(dark.keys()))
    if only_dark:
        real = [s for s in only_dark if not s.startswith("border:")]
        if real:
            issues.append(f"仅在 dark: {real}")
    if only_light:
        real = [s for s in only_light if not s.startswith("border:")]
        if real:
            issues.append(f"仅在 light: {real}")
    if issues:
        for i in issues:
            print(f"  ✗ {i}")
        return False
    print("  ✓ 选择器结构同步")
    return True


def main():
    tokens = load_radius_tokens()
    if not tokens:
        sys.exit(1)

    if "--generate" in sys.argv:
        output = os.path.join(PROJECT_DIR, "build", "res", "theme")
        print(f"生成 QSS 到: {output}")
        generate_qss(tokens, output)
        return

    # 默认: --check 模式
    print(f"验证 dark/light 结构同步...")
    ok = check_sync(
        os.path.join(THEME_DIR, "theme-dark.qss"),
        os.path.join(THEME_DIR, "theme-light.qss"),
    )
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
