"""Verify shader identity, draw proxies and captured PNGs without launching GMod."""

import json
import sys

from compile_lab import OUT

MODES = ("default", "warm", "enabled", "absent", "broken", "nomodule", "loss", "queued")


def verify(mode):
    directory = OUT / mode
    result = json.loads((directory / "lt_result.txt").read_text(encoding="utf8"))
    assert result["mode"] == mode and not result.get("error"), result
    frames = result["frames"]
    stock = "VertexLitGeneric"
    toon = "Gmod-lilToon"

    def png(label):
        data = (directory / ("lt_" + label.lower() + ".png")).read_bytes()
        assert data.startswith(b"\x89PNG\r\n\x1a\n"), (mode, label)
        return data

    def check(label, reference="before", shader=stock, proxy=True, channel=0):
        f = frames[label]
        assert f["shader"] == shader and f["control"] == stock, (mode, label, f)
        assert (f["proxy"] > 0) == proxy, (mode, label, f)
        assert f["right"][:3] == frames["before"]["right"][:3], (mode, label, f)
        assert f["left"][channel] > 160, (mode, label, f)
        if reference != "otherSkin":
            assert max(v for i, v in enumerate(f["left"][:3]) if i != channel) < 100, (
                mode,
                label,
                f,
            )
        assert png(label) == png(reference), (mode, label, reference)

    assert frames["before"]["right"][2] > 160
    check("before")
    check("panelBefore", "panelBefore")
    if mode == "nomodule":
        assert result["probe"] == "no-module"
        check("noModule")
        return result
    assert result["probe"] == "ready"
    assert result["queue"] == result["finalQueue"]
    if mode == "enabled":
        assert result["queue"] == "single"
    expect = {"broken": "invalid-vmt", "absent": "fallback"}.get(mode, "enabled")
    assert result["check"] == ("validated" if expect == "enabled" else expect), result
    assert result["on"] == expect
    check("after")
    check("newAfter")
    check("panelAfter", "panelBefore")
    if expect != "enabled":
        assert result["off"] == "unchanged"
        for label in ("warm", "shared", "new"):
            check(label)
        check("panelOn", "panelBefore")
        return result
    for label in ("warm", "shared", "new", "skinBack", "unmasked"):
        check(label, "warm", toon, channel=1)
    check("panelOn", "panelOn", toon, channel=1)
    check("otherSkin", "otherSkin", toon, False)
    assert frames["otherSkin"]["left"][1] > 160
    check("override", "override", toon, False, 2)
    assert frames["override"]["left"] == frames["override"]["right"]
    if mode == "warm":
        check("donor", "warm", stock, False, 1)
    if mode == "queued":
        assert result["queue"] == "queued"
        for i in range(1, 9):
            check(f"queuedOn{i}", "warm", toon, channel=1)
            check(f"queuedOff{i}")
    if mode == "loss":
        assert result["loss"] == "restored" and result["off"] == "unchanged"
        check("loss")
        check("newLoss")
    else:
        assert result["off"] == "restored"
        assert 0 < result["p50"] <= result["p95"] <= result["worst"]
        check("last")
    return result


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("requires assertions")
    for mode in sys.argv[1:] or MODES:
        if mode not in MODES:
            raise ValueError(mode)
        result = verify(mode)
        print(
            "PASS",
            mode,
            {
                k: round(v, 4) if isinstance(v, float) else v
                for k, v in result.items()
                if k != "frames"
            },
        )
