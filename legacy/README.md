# Legacy: Arduino Due + 4D LCD + Kenwood

Оригинальная прошивка 2016–2019 для:

- Arduino Due + DUECANshield (dual CAN)
- 4D Systems uLCD-24PTU (Genie)
- Перехват кнопок руля (SWM) → **импульсы Kenwood** на провод SWC
- Профиль бензинового **B5254T2** US (`data/2005_xc70_b5254t2_aw55_us.h`)

Сюда перенесено как архив и справочник по:

- формату VIDA-запросов (`0x0FFFFE`, `A6`/`A5`)
- адресам TCM/DEM/REM
- pinout и фото в `doc/`

**Не используйте** этот код для новой сборки со штатной HU-650: Kenwood-часть и 4D LCD не нужны. Активный путь — `../firmware/` + `../music/`.
