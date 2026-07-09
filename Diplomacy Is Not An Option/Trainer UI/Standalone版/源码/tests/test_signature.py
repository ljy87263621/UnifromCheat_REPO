from dino_trainer.signature import Pattern, choose_nearest_match


def test_pattern_scan_supports_wildcards():
    pattern = Pattern.parse("48 8B ?? 90")

    assert pattern.find_all(bytes.fromhex("90 48 8B 11 90 48 8B 22 91")) == [1]


def test_choose_nearest_match_uses_anchor_and_hint():
    assert choose_nearest_match([0x1000, 0x2000, 0x3000], anchor_offset=0x10, rva_hint=0x2010) == 0x2010


def test_pattern_rejects_invalid_tokens():
    try:
        Pattern.parse("48 nope")
    except ValueError as exc:
        assert "invalid pattern token" in str(exc)
    else:
        raise AssertionError("invalid token was accepted")
