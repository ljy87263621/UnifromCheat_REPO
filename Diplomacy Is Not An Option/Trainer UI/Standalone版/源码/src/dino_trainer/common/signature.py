from __future__ import annotations

from dataclasses import dataclass


@dataclass(frozen=True)
class Pattern:
    values: tuple[int, ...]
    mask: tuple[bool, ...]

    @classmethod
    def parse(cls, text: str) -> "Pattern":
        values: list[int] = []
        mask: list[bool] = []
        for token in text.split():
            if token in {"?", "??"}:
                values.append(0)
                mask.append(False)
                continue
            try:
                value = int(token, 16)
            except ValueError as exc:
                raise ValueError(f"invalid pattern token: {token}") from exc
            if not 0 <= value <= 0xFF or len(token) > 2:
                raise ValueError(f"invalid pattern token: {token}")
            values.append(value)
            mask.append(True)
        if not values:
            raise ValueError("pattern must contain at least one token")
        return cls(tuple(values), tuple(mask))

    @property
    def size(self) -> int:
        return len(self.values)

    def find_all(self, data: bytes) -> list[int]:
        if self.size > len(data):
            return []
        try:
            anchor_index = next(index for index, enabled in enumerate(self.mask) if enabled)
        except StopIteration:
            anchor_index = 0
        anchor_value = self.values[anchor_index]
        matches: list[int] = []
        search_from = 0
        last_start = len(data) - self.size
        while search_from <= len(data):
            if self.mask[anchor_index]:
                found = data.find(bytes([anchor_value]), search_from)
                if found < 0:
                    return matches
                start = found - anchor_index
                search_from = found + 1
                if start < 0 or start > last_start:
                    continue
            else:
                start = search_from
                search_from += 1
                if start > last_start:
                    return matches
            for index, expected in enumerate(self.values):
                if self.mask[index] and data[start + index] != expected:
                    break
            else:
                matches.append(start)
        return matches


def choose_nearest_match(matches: list[int], *, anchor_offset: int, rva_hint: int) -> int:
    if not matches:
        raise ValueError("cannot choose from an empty match set")
    return min((start + anchor_offset for start in matches), key=lambda anchor: abs(anchor - rva_hint))
