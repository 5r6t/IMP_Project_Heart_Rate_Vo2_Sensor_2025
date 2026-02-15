# IMP_project_2025

**Microprocessors and Embedded Systems; Assignment Š10 – ESP32: Měření srdečního tepu [digitální senzor]**
using ESP-IDF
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
  - Video nahrajete na (youtube, google disk, etc)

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

---

## Finálne zapojenie
![](documentation/11039756.jpeg)

---
# Hodnocení projektu IMP: xmervaj00
- Dokumentace (až 4 b): 3
- Funkčnost (až 5 b): 5
- Prezentace (až 1 b): 1
- Kvalita implementace (až 4 b): 4
- Celkem (až 14 b): 13.0
Komentář: Dokumentaci bych označil za solidně zpracovanou. Jen bych se pozastavil nad tím, že když už si s tím dáte takovou práci, tak proč není sekce 2.5 zaměřena trošku detailněji na popis samotné implementace. Vy tam sice máte teoreticky rozsebráno, co se zhruba odehrává, ale nevidím zde přímou naváznost na konkrétní datové struktury, použité funkce či realizované implemetačníé postupy. Prostě ta architektura firmware není z dokumentace úplně patrná. A to stačilo sem dát např. vývojový diagram s uvedením konkrétních funkcí či obdobný prvek. Co se týče komentářů zdrojového kódu, tak zde jsem veskrze spokojen. Kladně hodnotím realizaci uživatelského rozhraní na OLED displeji a jeho ovládání prostřednictvím rotačního enkodéru. Přesnost měžení tepu máte porovnanou s chytrými hodinkami, čož je jedině dobře. Tím pádem je vidět, že vám měření funguje docela rozumně.
