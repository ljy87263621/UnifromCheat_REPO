from __future__ import annotations

import argparse
import json
from pathlib import Path
from typing import Any


FOCUS_KEYWORDS = (
    "GameState",
    "Resource",
    "Construction",
    "Build",
    "Building",
    "Population",
    "Citizen",
    "Tree",
    "Wood",
    "Gather",
    "Research",
    "Day",
)


def iter_classes(dump: dict[str, Any]):
    for image in dump.get("images", []):
        for item in image.get("classes", []):
            yield image.get("name", ""), item


def is_focus_class(class_item: dict[str, Any]) -> bool:
    full_name = class_item.get("fullName", "")
    if full_name.startswith(("System.", "Unity.", "Microsoft.")):
        return False
    return any(keyword.lower() in full_name.lower() for keyword in FOCUS_KEYWORDS)


def compact_class(class_item: dict[str, Any]) -> dict[str, Any]:
    return {
        "fullName": class_item.get("fullName", ""),
        "fields": class_item.get("fields", []),
        "methods": class_item.get("methods", []),
    }


def write_markdown(path: Path, dump: dict[str, Any], focus_classes: list[dict[str, Any]]) -> None:
    image_count = len(dump.get("images", []))
    class_count = sum(1 for _ in iter_classes(dump))
    lines = [
        "# Diplomacy Is Not An Option Mono SDK Dump",
        "",
        f"- Process: `{dump.get('process', '')}`",
        f"- Collector: `{dump.get('collector', '')}`",
        f"- Generated at UTC: `{dump.get('generatedAt', '')}`",
        f"- Images: `{image_count}`",
        f"- Classes: `{class_count}`",
        f"- Focus classes: `{len(focus_classes)}`",
        "",
        "## Current ResourceState Layout",
        "",
        "| Field | Offset | Client meaning |",
        "| --- | ---: | --- |",
        "| foodValue | 0x00 | Food |",
        "| foodMaxValue | 0x04 | Food cap |",
        "| woodValue | 0x08 | Wood |",
        "| stoneValue | 0x0C | Stone |",
        "| ironValue | 0x10 | Iron |",
        "| moneyValue | 0x14 | Coin |",
        "| soulsValue | 0x18 | Crystal |",
        "",
        "## Focus Classes",
        "",
    ]

    for item in focus_classes[:160]:
        lines.append(f"### {item.get('fullName', '')}")
        fields = item.get("fields", [])
        methods = item.get("methods", [])
        if fields:
            lines.append("")
            lines.append("Fields:")
            for field in fields[:48]:
                offset = field.get("offset")
                offset_text = f"0x{offset:X}" if isinstance(offset, int) else str(offset or "")
                lines.append(f"- `{field.get('name', '')}` `{offset_text}` `{field.get('type', '')}`")
        if methods:
            lines.append("")
            lines.append("Methods:")
            for method in methods[:64]:
                signature = method.get("signature", "")
                suffix = f" `{signature}`" if signature else ""
                lines.append(f"- `{method.get('name', '')}`{suffix}")
        lines.append("")

    path.write_text("\n".join(lines).rstrip() + "\n", encoding="utf-8")


def build_sdk(raw_path: Path, output_dir: Path) -> None:
    dump = json.loads(raw_path.read_text(encoding="utf-8"))
    output_dir.mkdir(parents=True, exist_ok=True)
    full_path = output_dir / "DiplomacySDK.mono.json"
    focus_path = output_dir / "DiplomacySDK.focus.json"
    markdown_path = output_dir / "DiplomacySDK.md"

    focus_classes = [compact_class(item) for _, item in iter_classes(dump) if is_focus_class(item)]
    full_path.write_text(json.dumps(dump, ensure_ascii=False, indent=2), encoding="utf-8")
    focus_path.write_text(json.dumps(focus_classes, ensure_ascii=False, indent=2), encoding="utf-8")
    write_markdown(markdown_path, dump, focus_classes)


def main() -> int:
    parser = argparse.ArgumentParser(description="Build SDK artifacts from Cheat Engine MonoDataCollector JSON.")
    parser.add_argument("raw_json", type=Path)
    parser.add_argument("--output-dir", type=Path, default=Path("sdk"))
    args = parser.parse_args()
    build_sdk(args.raw_json, args.output_dir)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
