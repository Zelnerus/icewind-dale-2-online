from pathlib import Path
import re

# Update only these options. Do not rewrite comments, encoding or other game profiles.
OPTIONS = {
    "ddraw.ini": {
        "ddraw": {
            "fullscreen": "true",
            "windowed": "true",
            "maintas": "true",
            "aspect_ratio": "16:9",
        },
        "iwd2": {"resolutions": "2", "inject_resolution": "1920x1080"},
    },
    "icewind2.ini": {
        "Program Options": {
            "Full Screen": "1",
            "3D Acceleration": "0",
            "BitsPerPixel": "16",
        }
    },
}


def normalize(data, options):
    if b"\0" in data:
        raise SystemExit("Unsupported INI encoding")
    newline = b"\r\n" if b"\r\n" in data else b"\n"
    bom = b"\xef\xbb\xbf" if data.startswith(b"\xef\xbb\xbf") else b""
    lines = data[len(bom) :].splitlines(keepends=True)
    for section, keys in options.items():
        starts = [
            (i, r.group(1).lower())
            for i, line in enumerate(lines)
            if (r := re.match(rb"^\s*\[([^\]]+)\]", line))
        ]
        found = [i for i, name in starts if name == section.encode().lower()]
        if len(found) > 1:
            raise SystemExit("Duplicate INI section")
        if not found:
            if lines and not lines[-1].endswith(b"\n"):
                lines[-1] += newline
            lines.append(b"[" + section.encode() + b"]" + newline)
            found = [len(lines) - 1]
        start = found[0]
        end = next((i for i, _ in starts if i > start), len(lines))
        missing = []
        for key, value in keys.items():
            matches = []
            for i in range(start + 1, end):
                left, sep, right = lines[i].partition(b"=")
                if sep and left.strip().lower() == key.encode().lower():
                    matches.append(i)
                    suffix = re.search(rb"[ \t]*(?:[;#].*?)?[\r\n]*\Z", right).group()
                    if (
                        right[: len(right) - len(suffix)].strip().lower()
                        != value.encode()
                    ):
                        lines[i] = left + b"=" + value.encode() + suffix
            if len(matches) > 1:
                raise SystemExit("Duplicate INI option")
            if not matches:
                missing.append(key.encode() + b"=" + value.encode() + newline)
        if missing:
            if not lines[end - 1].endswith(b"\n"):
                lines[end - 1] += newline
            lines[end:end] = missing
    return bom + b"".join(lines)


def settings(folder, apply=False):
    changed = False
    for name, options in OPTIONS.items():
        path = folder / name
        if not path.is_file():
            continue
        original = path.read_bytes()
        updated = normalize(original, options)
        if updated != original:
            changed = True
            if apply:
                path.write_bytes(updated)
    return changed
