# Microprocessors and Embedded Systems 2025
**Assignment Š10 – ESP32: Heart rate measurement [digital sensor]**
using ESP-IDF
---
**Supervisor:** Václav Šimek (simekv@fit.vutbr.cz)

Using any development kit based on the ESP32 SoC from Espressif and a suitable sensor with a digital output (I2C communication interface), implement a system for measuring heart rate.

---

## Specification of Implementation Requirements

Using the Espressif ESP32 microcontroller, a MAX30102 heart rate/pulse oximeter sensor module, a graphical OLED display, and the ESP-IDF application frameworks, create a system for measuring heart rate.

The mentioned sensor can measure not only heart rate, but also blood oxygen saturation levels. Furthermore, this sensor is equipped with an I2C communication interface, through which the measured data can be read in digital representation.

This data will be clearly displayed on the graphical OLED display, which you will connect to the borrowed development platform based on the ESP32 SoC.

---

## Documentation, Submission, and Project Evaluation

- Create clear documentation covering the preparation, method of implementation, functionality, and properties of the project solution.
- Submit the solution (the project, without binary files buildable from the source files in the project, and the documentation in both source and binary, i.e., PDF, form) via the IS in a single ZIP archive named according to your login (e.g., `xlogin00.zip`).
- Demonstration of the solution is implicitly assumed to be in a remote form, where you create a short demonstration video proving the properties of the resulting solution.
  - Upload the video to (YouTube, Google Drive, etc.)

- The overall evaluation of the project will be carried out based on the consideration of several partial components:
  - documentation (up to 4 points)
  - functionality (up to 5 points)
  - presentation (up to 1 point)
  - overall quality (up to 4 points)
- In the case of an exceptionally high-quality solution, bonus points may be awarded (a non-claimable component).

---

## Supporting Materials for Project Solution

- [Wemos D1 R32 board wiring diagram](https://www.fit.vutbr.cz/~simekv/IMP_projekt_board_ESP32_Wemos_D1_R32.pdf)
- [Detailed manual for the Wemos D1 R32 board](https://www.fit.vutbr.cz/~simekv/IMP_projekt_board_ESP32_Wemos_D1_R32_manual.pdf)
- [Heart rate detector module](https://www.hwkitchen.cz/max30102-snimac-pro-srdecni-tep-a-pulzni-oxymetr/)
- [Example of using the heart rate detector module with ESP32](https://microcontrollerslab.com/esp32-heart-rate-pulse-oximeter-max30102/)
- [0.96" OLED display module, SPI interface](https://www.hadex.cz/m508a-displej-oled-096-128x64-znaku-7pinu-bily/)
- [Example of using the display module with ESP32](https://www.electronicshub.org/esp32-oled-display/)
- [Control element module – rotary encoder KY-040](https://elty.pl/cs_CZ/p/Impulsni-modul-snimace-KY-040/1155)

---

## Submission Deadline

**21.12.2025 23:59:59**

---

## Wiring
![](documentation/11039756.jpeg)

---
## Evaluation
- Documentation: 3/4 points
- Functionality: 5/5 points
- Presentation: 1/1 points
- Implementation quality: 4/4 points
- **Final result: 13/14 points**

Komentář: Dokumentaci bych označil za solidně zpracovanou. Jen bych se pozastavil nad tím, že když už si s tím dáte takovou práci, tak proč není sekce 2.5 zaměřena trošku detailněji na popis samotné implementace. Vy tam sice máte teoreticky rozsebráno, co se zhruba odehrává, ale nevidím zde přímou naváznost na konkrétní datové struktury, použité funkce či realizované implemetačníé postupy. Prostě ta architektura firmware není z dokumentace úplně patrná. A to stačilo sem dát např. vývojový diagram s uvedením konkrétních funkcí či obdobný prvek. Co se týče komentářů zdrojového kódu, tak zde jsem veskrze spokojen. Kladně hodnotím realizaci uživatelského rozhraní na OLED displeji a jeho ovládání prostřednictvím rotačního enkodéru. Přesnost měžení tepu máte porovnanou s chytrými hodinkami, čož je jedině dobře. Tím pádem je vidět, že vám měření funguje docela rozumně.

**Translation:**
Comment: I would describe the documentation as solidly prepared. I would just pause to wonder why, when you put so much work into it, section 2.5 isn't focused a bit more closely on describing the implementation itself. You do have a theoretical breakdown of roughly what happens there, but I don't see a direct connection to specific data structures, used functions, or implemented procedures. Simply put, the firmware architecture is not entirely apparent from the documentation. And it would have been enough to put, for example, a flowchart listing specific functions or a similar element here. As for the source code comments, I am mostly satisfied here. I positively evaluate the implementation of the user interface on the OLED display and its control via the rotary encoder. You have compared the heart rate measurement accuracy with a smartwatch, which is definitely good. Thus, it can be seen that your measurement works quite reasonably.

## License
This project is licensed under the GNU General Public License v3.0 or later.

See the LICENSE file for details.

Copyright (C) 2026 Jaroslav Mervart
