# IMP_project_2025

**Microprocessors and Embedded Systems; Assignment Š10 – ESP32: Měření srdečního tepu [digitální senzor]**

**Ing. Václav Šimek**

---

## Popis

**Vedoucí:** Václav Šimek (simekv@fit.vutbr.cz)

S využitím libovolného vývojového kitu na bázi SoC ESP32 od společnosti Espressif a vhodného senzoru s číslicovým výstupem (komunikační rozhraní I2C) realizujte systém pro měření srdečního tepu.

---

## Upřesnění požadavků na implementaci

S využitím mikrokontroleru Espressif ESP32, modulu se snímačem srdečního tepu/pulzního oxymetru MAX30102, grafického OLED displeje a aplikačních rámců ESP-IDF vytvořte systém pro měření srdečního tepu.

Uvedený sensor dokáže měřit nejen srdeční tep, ale i míru okysličení krve. Dále je tento senzor vybaven komunikačním rozhraním I2C, přes které lze měřené údaje vyčítat v digitální reprezentaci.

Tyto údaje budou přehledně zobrazeny na grafickém OLED displeji, který připojíte k zapůjčené vývojové platformě na bázi SoC ESP32.

---

## Dokumentace, odevzdání a hodnocení projektu

- Vytvořte přehlednou dokumentaci k přípravě, způsobu realizace, k funkčnosti a vlastnostem řešení projektu.
- Řešení (projekt, bez binárních souborů sestavitelných na základě zdrojových souborů v projektu, a dokumentaci ve zdrojové i binární, tj. PDF, podobě) odevzdávejte prostřednictvím IS v jediném ZIP archívu pojmenovaném dle vašeho loginu (např. `xlogin00.zip`).
- Předvedení řešení se implicitně předpokládá distanční formou, kdy vytvoříte krátké demonstrační video prokazující vlastnosti výsledného řešení.
  - Video nahrajete na youtube -- provide link in documentation?

- Souhrnné hodnocení projektu bude provedeno na základě zohlednění několika dílčích složek:
  - dokumentace (až 4 body)
  - funkčnost (až 5 bodů)
  - prezentace (až 1 bod)
  - celková kvalita (až 4 body)
- V případě mimořádně kvalitního řešení může být přistoupeno k udělení bonusových bodů (nenároková složka).

---

## Podpůrné materiály k řešení projektu

- [Schéma zapojení desky Wemos D1 R32](https://www.fit.vutbr.cz/~simekv/IMP_projekt_board_ESP32_Wemos_D1_R32.pdf)
- [Podrobný manuál k desce Wemos D1 R32](https://www.fit.vutbr.cz/~simekv/IMP_projekt_board_ESP32_Wemos_D1_R32_manual.pdf)
- [Modul s detektorem srdečního tepu](https://www.hwkitchen.cz/max30102-snimac-pro-srdecni-tep-a-pulzni-oxymetr/)
- [Příklad použití modulu s detektorem srdečního tepu a ESP32](https://microcontrollerslab.com/esp32-heart-rate-pulse-oximeter-max30102/)
- [Modul s OLED displejem 0,96", SPI rozhraní](https://www.hadex.cz/m508a-displej-oled-096-128x64-znaku-7pinu-bily/)
- [Příklad použití modulu s displejem a ESP32](https://www.electronicshub.org/esp32-oled-display/)
- [Modul s ovládacím prvkem – rotační enkodér KY-040](https://elty.pl/cs_CZ/p/Impulsni-modul-snimace-KY-040/1155)

---

## Termín odevzdání

**21.12.2025 23:59:59**


Display? Original link confusing: https://www.rhydolabz.com/0.96inch-oled-display-module-spi-i2c-128x64-7-pin-white?search=0.96%207%20pin
git repo for display driver: https://github.com/nopnop2002/esp-idf-ssd1306

MENUCONFIG OLED
```
(0) GRAM X OFFSET
[ ] Flip upside down
(23) MOSI GPIO number
(18) SCLK GPIO number
(5) CS GPIO number
(17) DC GPIO number
(16) RESET GPIO number
```
SENZOR ON
SCL <= SCL
SDA <= SDA

ENCODER ON
GPIO27 <= SW
GPIO25 <= CLK
GPIO26 <= DT
