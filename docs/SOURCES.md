# Источники документации

Сканы не хранятся в git (см. `.gitignore`), лежат локально в `docs/manuals/`.

- Service manual A80RC MkI/MkII (316 стр., OCR):
  https://www.reeltoreel.nl/studer/ocr/Products/Recording_Analog/A80RC_MkI-II/Manuals/A80RC_MkI_MkII_Serv_OCR_Searchable_PvdM.pdf
- A80RC MkII Service Update (46 стр., OCR):
  https://www.reeltoreel.nl/studer/ocr/Products/Recording_Analog/A80RC_MkI-II/Manuals/A80RC_MkII_Serv_Update_OCR_Searchable_PvdM.pdf

## Ключевые страницы (номер страницы PDF)

| Стр. | Содержание |
|------|------------|
| 119–122 | Описание работы звуковой электроники |
| 195 | Audio block diagram |
| 216–217 | Record amplifier 1.080.982: плата, перечень, схема, EQ-карты 1.080.920–928 |
| 218–219 | Reproduce amplifier 1.080.986: плата, перечень, схема, EQ-карты 1.080.921–929 |
| 200–203 | Oscillator 1.080.984 / 1.081.987 (150 кГц) |
| 220–221 | Mono-stereo switch 1.080.939 |

Рендеры схем 300 dpi: `docs/schem/` (получены `pdftoppm -r 300`).
