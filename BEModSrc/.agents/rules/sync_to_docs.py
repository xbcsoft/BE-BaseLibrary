#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
将当前 rules 目录下的白易规范 Markdown 文档通过 md2html.exe 转换为 HTML，
按目标文档库的文件名映射重命名并覆盖复制到：
    D:\Develop\文档\C_C++\笔记\DataBase\白易
"""

import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from urllib.parse import quote

# ==================== 配置区 ====================
MD2HTML_EXE = Path(r"D:\AiSoft\mht2htm\md2htm\md2html.exe")
TARGET_DIR = Path(r"D:\Develop\文档\C_C++\笔记\DataBase\白易")

# 源 Markdown 文件名 -> 目标 HTML 文件名
FILE_MAP = [
    ("index.md", "基础库纲要.html"),
    ("BECore(轻量版).md", "轻量版快速查阅.html"),
    ("BECore(完整版).md", "完整版深入学习.html"),
    ("BEWin32UI(用户窗口程序版).md", "用户窗口程序规范.html"),
    ("BEWin32UI(窗口UI模块开发版).md", "窗口UI控件模块开发规范.html"),
    ("文本扩展函数开发规范.md", "文本扩展函数开发规范.html"),
]
# ================================================


def rewrite_md_links(html_path: Path, mapping: list[tuple[str, str]]) -> None:
    """将 HTML 内指向映射中 .md 文件的相对链接同步改写为目标 .html 文件名。"""
    text = html_path.read_text(encoding="utf-8")
    updated = text
    for src_md, dst_html in mapping:
        encoded_src = quote(src_md, safe="()_-.")
        updated = updated.replace(f'href="{encoded_src}"', f'href="{dst_html}"')
        updated = updated.replace(f'href="{src_md}"', f'href="{dst_html}"')
    if updated != text:
        html_path.write_text(updated, encoding="utf-8")


def main() -> int:
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")

    parser = argparse.ArgumentParser(description="将 rules 下的 MD 文档转 HTML 并覆盖到白易笔记目录")
    parser.add_argument("-d", "--delete-first-h", action="store_true", help="透传 -d 给 md2html.exe（删除首个标题）")
    parser.add_argument("--dry-run", action="store_true", help="仅打印映射与操作，不实际执行")
    args = parser.parse_args()

    src_dir = Path(__file__).resolve().parent

    if not MD2HTML_EXE.is_file():
        raise FileNotFoundError(f"找不到 md2html.exe：{MD2HTML_EXE}")
    if not TARGET_DIR.is_dir():
        raise FileNotFoundError(f"找不到目标目录：{TARGET_DIR}")

    with tempfile.TemporaryDirectory(prefix="rules_md2html_") as tmp:
        tmp_dir = Path(tmp)
        for src_name, dst_name in FILE_MAP:
            src_path = src_dir / src_name
            if not src_path.is_file():
                print(f"[跳过] 源文件不存在：{src_path}")
                continue

            tmp_html = tmp_dir / dst_name
            dst_path = TARGET_DIR / dst_name

            if args.dry_run:
                print(f"[预览] {src_name} -> {dst_path}")
                continue

            cmd = [str(MD2HTML_EXE)]
            if args.delete_first_h:
                cmd.append("-d")
            cmd.extend([str(src_path), str(tmp_html)])

            result = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
            if result.returncode != 0 or not tmp_html.is_file():
                raise RuntimeError(
                    f"转换失败：{src_name}\nstdout: {result.stdout}\nstderr: {result.stderr}"
                )

            rewrite_md_links(tmp_html, FILE_MAP)
            shutil.copy2(tmp_html, dst_path)
            size_kb = dst_path.stat().st_size / 1024
            print(f"[完成] {src_name} -> {dst_name} ({size_kb:.1f} KB)")

    print(f"全部同步完成 -> {TARGET_DIR}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print(f"[错误] {exc}", file=sys.stderr)
        sys.exit(1)
