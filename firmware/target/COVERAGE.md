# Black Pearl image inventory

Offsets refer to the original file. Ranges are half-open. Runtime addresses account for SRAM relocation.
The replacement slots include C functions, constants and linker padding. Their size measures reserved space.
The four former service fragments have been removed. Raw host memory and flash transfers are unsupported. The row count excludes handwritten assembly, inline assembly, register frames and padding.

| Representation | Original bytes |
| --- | ---: |
| C constants | 10,568 |
| Factory C data | 3,147 |
| Fill | 135,965 |
| Handwritten assembly | 3,748 |
| Image header | 92 |
| Initialized SRAM | 25,776 |
| Replacement slots | 82,848 |
| Total | 262,144 |

435 replacement ranges. No disassembly fragments are linked into these slots.
[FUNCTIONS.tsv](FUNCTIONS.tsv) lists 385 Ghidra candidates by entry location. Sizes can span unrelated blocks and the list can miss indirect entries.
[RANGES.tsv](RANGES.tsv) accounts for every byte and reports how many changed in the sealed build.
