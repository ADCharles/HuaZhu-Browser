"""Verify the pinned tag and both sides of the patch series entirely in memory."""

import base64
import concurrent.futures
import json
from pathlib import Path
import re
import sys
from urllib.request import urlopen

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import prepare

UPSTREAM = "https://chromium.googlesource.com/chromium/src/+/"
MIRROR = "https://raw.githubusercontent.com/chromium/chromium/"
HUNK = re.compile(rb"@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@")


def fetch(name):
    if not re.fullmatch(r"(build|chrome|components|tools|ui)/[\w./-]+", name):
        raise ValueError(name)
    commit = prepare.SPEC["commit"]
    for origin in (UPSTREAM, MIRROR, UPSTREAM):
        try:
            url = f"{origin}{commit}/{name}"
            if origin == UPSTREAM:
                url += "?format=TEXT"
            with urlopen(url, timeout=20) as response:
                raw = response.read(4 * 1024 * 1024)
            if origin == UPSTREAM:
                raw = base64.b64decode(raw, validate=True)
            if raw and not raw.startswith(b"<!DOCTYPE"):
                return name, raw
        except (OSError, ValueError) as exc:
            error = str(exc)
            continue
        error = "响应为空或格式异常"
    raise ValueError(f"{name} {error}")


def verify_context(name, original, patch):
    """Check exact line numbers as well as text, with no offset or fuzz."""
    old = original.splitlines(keepends=True)
    result = []
    pos = 0
    hunks = re.split(rb"(?m)(?=^@@ -)", patch)[1:]
    if not hunks:
        raise ValueError(f"{name} 缺少修改区段")
    for hunk in hunks:
        header, body = hunk.split(b"\n", 1)
        start, count, new_start, new_count = map(int, HUNK.fullmatch(header).groups(b"1"))
        start -= int(count > 0)
        new_start -= int(new_count > 0)
        lines = body.splitlines(keepends=True)
        before = [line[1:] for line in lines if line[:1] in (b" ", b"-")]
        after = [line[1:] for line in lines if line[:1] in (b" ", b"+")]
        if (start < pos or len(before) != count or len(after) != new_count
                or old[start:start + count] != before
                or any(line[:1] not in (b" ", b"-", b"+") for line in lines)):
            raise ValueError(f"{name} 的源文件上下文与补丁不符 {header!r}")
        result.extend(old[pos:start])
        if len(result) != new_start:
            raise ValueError(f"{name} 的目标位置与补丁不符 {header!r}")
        result.extend(after)
        pos = start + count
    return b"".join(result + old[pos:])


def verify():
    spec = prepare.SPEC
    with urlopen(f"{UPSTREAM}refs/tags/{spec['tag']}?format=JSON", timeout=20) as r:
        tag = json.loads(r.read().split(b"\n", 1)[1])
    if tag["commit"] != spec["commit"]:
        raise ValueError("上游标签与固定提交不一致。")

    names, extra, payload = prepare.changes()
    pieces = re.split(rb"(?m)(?=^diff --git )", payload)[1:]
    sources = []
    for name, patch in zip(names, pieces):
        prepare.checked_path(prepare.ROOT, name)
        if b"\n--- /dev/null\n" not in patch:
            sources.append(name)
    print(f"Chromium {spec['tag']}，读取 {len(sources)} 个上游文件。", flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
        original = dict(pool.map(fetch, sources))
    if prepare.fingerprint(original) != spec["source_sha256"]:
        raise ValueError("源文件摘要与清单不一致。")
    final = {}
    for name, patch in zip(names + list(extra), pieces, strict=True):
        data = verify_context(name, original.get(name, b""), patch)
        if name in extra:
            if data != extra[name]:
                raise ValueError(name)
        elif data:
            final[name] = data
    if prepare.fingerprint(final) != spec["patched_sha256"]:
        raise ValueError("补丁结果摘要与清单不一致。")
    print(f"{len(names)} 个补丁路径和 {len(extra)} 个新增文件均通过校验。")
    return final | extra


if __name__ == "__main__":
    verify()
