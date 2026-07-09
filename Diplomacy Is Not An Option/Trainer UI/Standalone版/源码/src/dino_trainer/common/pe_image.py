from __future__ import annotations

import struct
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class PESection:
    name: str
    virtual_address: int
    virtual_size: int
    raw_pointer: int
    raw_size: int

    @property
    def mapped_size(self) -> int:
        return max(self.virtual_size, self.raw_size)

    def contains_rva(self, rva: int) -> bool:
        return self.virtual_address <= rva < self.virtual_address + self.mapped_size


class PEImage:
    def __init__(self, path: str | Path):
        self.path = Path(path)
        self.data = self.path.read_bytes()
        self.sections = self._parse_sections()

    def _parse_sections(self) -> list[PESection]:
        if self.data[:2] != b"MZ":
            raise ValueError(f"{self.path} is not a PE image")
        pe_offset = struct.unpack_from("<I", self.data, 0x3C)[0]
        if self.data[pe_offset : pe_offset + 4] != b"PE\0\0":
            raise ValueError(f"{self.path} is not a PE image")

        section_count = struct.unpack_from("<H", self.data, pe_offset + 6)[0]
        optional_header_size = struct.unpack_from("<H", self.data, pe_offset + 20)[0]
        section_offset = pe_offset + 24 + optional_header_size

        sections: list[PESection] = []
        for index in range(section_count):
            current = section_offset + index * 40
            name = self.data[current : current + 8].rstrip(b"\0").decode("ascii", errors="ignore")
            virtual_size, virtual_address, raw_size, raw_pointer = struct.unpack_from("<IIII", self.data, current + 8)
            sections.append(
                PESection(
                    name=name,
                    virtual_address=virtual_address,
                    virtual_size=virtual_size,
                    raw_pointer=raw_pointer,
                    raw_size=raw_size,
                )
            )
        return sections

    def rva_to_file_offset(self, rva: int) -> int:
        for section in self.sections:
            if section.contains_rva(rva):
                return section.raw_pointer + (rva - section.virtual_address)
        raise ValueError(f"RVA 0x{rva:X} is outside PE sections")

    def read_rva(self, rva: int, size: int) -> bytes:
        offset = self.rva_to_file_offset(rva)
        return self.data[offset : offset + size]

    def section_bytes(self, section_name: str = ".text") -> tuple[int, bytes]:
        for section in self.sections:
            if section.name == section_name:
                start = section.raw_pointer
                return section.virtual_address, self.data[start : start + section.raw_size]
        raise ValueError(f"section {section_name!r} not found")
