#!/usr/bin/env python3
"""Verify and embed compressed Docker image archives as base64 C++ data."""

from __future__ import annotations

import argparse
import base64
import hashlib
from pathlib import Path

EXPECTED = {
    "amd64": "8d6115206b75b8135366f845037f6a2b5f2ba0fef3a75e0a6ab44560a9a27dde",
    "arm64": "f6febfb85530fb1af85066438941119bdcc1d4371f7b9abad6920ee6ebdf3f7d",
}


def encoded_array(name: str, data: bytes) -> str:
    encoded = base64.b64encode(data).decode("ascii")
    chunks = [encoded[i : i + 96] for i in range(0, len(encoded), 96)]
    body = "\n".join(f'    "{chunk}"' for chunk in chunks)
    return f"inline constexpr char {name}[] =\n{body};\n"


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--amd64", type=Path, required=True)
    parser.add_argument("--arm64", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    images: dict[str, bytes] = {}
    for arch in ("amd64", "arm64"):
        path: Path = getattr(args, arch)
        data = path.read_bytes()
        actual = hashlib.sha256(data).hexdigest()
        if actual != EXPECTED[arch]:
            raise SystemExit(f"{path}: SHA-256 mismatch: {actual}")
        images[arch] = data

    args.output.parent.mkdir(parents=True, exist_ok=True)
    contents = [
        "#pragma once\n#include <cstddef>\n\nnamespace embedded_images {\n",
        encoded_array("amd64_base64", images["amd64"]),
        "inline constexpr std::size_t amd64_size = sizeof(amd64_base64) - 1;\n",
        encoded_array("arm64_base64", images["arm64"]),
        "inline constexpr std::size_t arm64_size = sizeof(arm64_base64) - 1;\n",
        "} // namespace embedded_images\n",
    ]
    args.output.write_text("\n".join(contents), encoding="ascii")
    total = sum(len(data) for data in images.values())
    print(f"Embedded verified amd64 and arm64 image archives ({total} bytes compressed).")


if __name__ == "__main__":
    main()
