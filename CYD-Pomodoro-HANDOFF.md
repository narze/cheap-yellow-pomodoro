# CYD Pomodoro Timer — Handoff for Claude Code

เป้าหมาย: เขียน firmware Pomodoro timer เองบน Cheap Yellow Display (CYD, ESP32-2432S028R) เป็นของใช้บนโต๊ะ ไม่ต้องต่อ Claude Code หรือ AI service ใด ๆ

> วิธีใช้ไฟล์นี้: วางไว้ที่ root ของ repo ใหม่ (เช่น `cyd-pomodoro/`) แล้วบอก Claude Code ว่า "อ่าน CYD-Pomodoro-HANDOFF.md แล้วเริ่มจาก Phase 0"

---

## 1. Hardware facts

ยืนยันจากการ research:

- บอร์ด: ESP32 + จอ 2.8" 320x240 + resistive touch (XPT2046) + microSD + RGB LED + LDR (light sensor) + ช่องลำโพง
- Flash 4MB, SRAM 520KB, ไม่มี PSRAM
- GPIO ที่ใช้ได้เองมีน้อย (~6 ขา)
- **CYD มีหลาย variant**: panel เป็น ILI9341 หรือ ST7789 ได้, บางรุ่น LCD กับ touch ใช้ SPI bus ร่วมกัน ทำให้จอ/ทัชแปลก ๆ
- ลำโพง: ตัวเล็กมาก เหมาะกับ beep/แจ้งเตือน และบางรุ่นไม่ติดลำโพงมาให้ (เป็นขั้วต่อ 2 pin ให้เสียบเอง)

Pin map ที่จำได้จากความรู้ทั่วไป **ต้อง verify กับ pinout ของบอร์ดจริงก่อนใช้**:
https://randomnerdtutorials.com/esp32-cheap-yellow-display-cyd-pinout-esp32-2432s028r/

| ส่วน | Pin (ตรวจสอบก่อน) |
|---|---|
| TFT: CS / DC / SCK / MOSI / MISO | 15 / 2 / 14 / 13 / 12 |
| TFT backlight | 21 |
| Touch XPT2046: CS / IRQ / CLK / MOSI / MISO | 33 / 36 / 25 / 32 / 39 |
| RGB LED (active-low) | 4 / 16 / 17 |
| LDR | 34 |
| Speaker (DAC) | 26 |
| SD CS | 5 |

## 2. Tech stack (แนะนำ)

- **PlatformIO + Arduino framework** (build/flash จาก CLI ได้ เหมาะกับ Claude Code)
- **LVGL 9** สำหรับ UI + **TFT_eSPI** + **XPT2046_Touchscreen**
- ทางเลือกที่เบากว่า: วาดเองด้วย TFT_eSPI sprite ถ้า LVGL กิน RAM เกินไป
- Wi-Fi/NTP ทำใน Phase 2 ไม่ใช่ MVP

Reference:
- Getting started: https://randomnerdtutorials.com/cyd/
- LVGL on CYD: https://randomnerdtutorials.com/?p=151091
- ชุมชน + ตัวอย่าง LVGL/ESPHome/ESP-IDF: https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display
- ของสำเร็จรูปไว้เทียบ UX (ไม่ต้องใช้โค้ด): Syncodoro, https://mhyeung.github.io/Syncodoro/

## 3. Spec

**State machine:** `IDLE → FOCUS → SHORT_BREAK → FOCUS → ... → LONG_BREAK → IDLE`

- ค่าเริ่มต้น: focus 25 นาที, short break 5, long break 15 หลังครบ 4 รอบ (ปรับได้)
- Controls (touch): Start/Pause, Reset, Skip
- UI: เวลาที่เหลือตัวใหญ่, ring/progress bar, label สถานะ, จุดนับรอบ (●●○○)
- สีตามสถานะ: focus = แดง/ส้ม, break = เขียว
- นับเวลาด้วย `millis()` (ไม่ใช้ `delay()` ที่บล็อก UI), ไม่ให้เวลาเพี้ยนตอน redraw

## 4. Phases

**Phase 0 — Bring-up (ทำก่อน!)**
1. สร้าง PlatformIO project (`esp32dev`, Arduino)
2. ทำให้จอขึ้นสี + backlight ติด
3. ทำให้ touch อ่านพิกัดได้ + calibrate
4. ตรวจว่าเป็น panel ILI9341 หรือ ST7789 และ LCD/touch SPI ใช้ร่วมกันหรือแยก
5. commit config ที่ใช้ได้เป็น baseline

**Phase 1 — MVP:** state machine + UI + ปุ่ม touch + RGB LED เปลี่ยนสีตามสถานะ

**Phase 2 — Polish:**
- beep ตอนจบ session (ถ้าต่อลำโพง)
- ปรับ backlight ตาม LDR, dim/sleep ตอนไม่มีใครแตะ
- บันทึกค่า (Preferences/NVS): ความยาว session, จำนวนรอบ
- หน้า settings

**Phase 3 — Optional:**
- Wi-Fi + NTP แสดงนาฬิกาตอน IDLE
- สถิติรายวัน (จำนวน pomodoro) เก็บใน NVS หรือ SD
- web page / MQTT หรือ webhook สำหรับสั่ง start/stop จากมือถือ
- เคส 3D print

## 5. กฎการทำงานกับ Claude Code

- ฮาร์ดแวร์ต้องมีคนจริงเสียบและทดสอบ: Claude build ผ่านได้ แต่ **flash/ดูจอ/ลองแตะ ต้องให้ผู้ใช้ทำแล้วรายงานผล** ห้ามสรุปว่า "ใช้ได้" จากการ compile ผ่านอย่างเดียว
- ทีละ phase, commit ทุกครั้งที่ baseline ใช้ได้
- ถ้าจอขาว/ทัชเพี้ยน ให้ไล่ตามลำดับ: variant ของ panel → pin → SPI bus ร่วม → rotation → calibration
- ใช้สาย USB ที่เป็น data cable (สาย charge-only จะไม่ขึ้น serial port)
- ถ้า RAM ไม่พอกับ LVGL: ลด buffer size หรือเปลี่ยนไปวาดเองด้วย TFT_eSPI

## 6. สิ่งที่ยังไม่รู้ (ถามผู้ใช้ตอนเริ่ม)

- ซื้อบอร์ดรุ่นไหนมาแล้วหรือยัง, micro-USB หรือ USB-C, ติดลำโพงมาไหม
- ใช้ OS อะไรบนเครื่องที่จะ flash (ผลต่อ serial port / driver CH340 หรือ CP210x)
- อยากได้ UI สไตล์ไหน (minimal / ring / มี mascot)
- ต้องการ Wi-Fi ตั้งแต่ MVP ไหม (ค่าเริ่มต้น: ไม่)
