# BTL Photo Printer Bridge

Print straight from your camera with a ~$10 ESP32-S3 board. Review a shot, press **SET**, and it comes out of the printer.

- **Camera to printer, no phone, computer or router.** The bridge runs its own Wi-Fi network; the camera joins it and sends each photo over Canon's built-in FTP transfer. Works at home or in the field.
- **USB cable or Wi-Fi to the printer.** Over USB ("IPP over USB") the print starts sooner; over Wi-Fi there's nothing to plug in.
- **Smart sizing.** Each photo is shrunk to the printer's native print size (1872 x 1248 dots for a borderless 4x6) before it's sent, so big camera files print fast and the printer has nothing left to scale. Photos that aren't 3:2 are trimmed to fill the paper (or kept whole with white strips, your choice).
- **Two print modes.** Print every photo you send, or only photos you've rated in camera (for example 3 stars and up).
- **Print queue.** Send several photos in a row; they wait their turn while the printer is busy.
- **Status page.** See the printer, the activity log and the exact camera settings at `http://btl-photo.local`.
- **Saved log.** The activity log is kept through restarts and unplugging, so a problem in the field can be read afterwards: **Saved log**, under Activity.

Tested with a **Canon EOS R6 Mark II** and a **Canon SELPHY CP1500**. Other cameras with FTP transfer and other printers that support IPP (AirPrint/Mopria) should work too; more printers are planned.

---

## What you need

| Part | Notes |
|---|---|
| **ESP32-S3** board with two USB-C ports | "ESP32-S3 N16R8" (16 MB flash, 8 MB PSRAM). PSRAM is needed for the print queue. |
| A camera with FTP transfer | Canon EOS R6 Mark II, R5, R3 and others. |
| A photo printer with IPP | Canon SELPHY CP1500 (Wi-Fi and USB). |
| For USB printing | A USB-C to USB-A (OTG) adapter and a good USB-A to USB-C cable. See "Printing over USB". |
| Optional touchscreen | 2.8" ILI9341 SPI TFT with XPT2046 touch, 240x320 (the common red board). See "Touchscreen". |

## Install (no Arduino needed)

Open **https://btltech1.github.io/esp32-photo-printer-bridge** in Chrome or Edge, plug the board's **UART** port into your computer and click **Install**.

The bridge starts its own Wi-Fi network, **BTL-Photo-xxxx** (password `printphoto`; the four characters are different on every board, and boards set up before v0.10.4 are plain **BTL-Photo**). Its page is at **http://192.168.4.1** on that network, and that's also the address the camera sends to. Nothing else is required for printing over the USB cable.

Right after installing, the page also offers to join your home Wi-Fi (2.4 GHz). That's optional: it lets the bridge reach a printer on your Wi-Fi and lets you open its page from your normal network at **http://btl-photo-xxxx.local** (the bridge's page shows its exact name). Once connected, the installer's dialog shows the bridge's home address next to its name.

When the bridge joins your home Wi-Fi it restarts, and your phone or computer drops off the bridge's own network. To get back to its page, either stay on your home Wi-Fi and use the address above, or rejoin the bridge's network and open `http://192.168.4.1`.

If the page sits on "Wrapping up" for more than a minute (some USB-serial chips don't let the browser reopen the port straight after flashing), the firmware is already installed: reload the page, click **Install** again, pick the port, and choose **Connect to Wi-Fi**. Or join the bridge's own network, open `http://192.168.4.1`, and enter your Wi-Fi under **Home Wi-Fi** there instead.

## Camera setup (Canon)

In the camera's network menu, create an **FTP transfer** connection. For the Wi-Fi network pick **BTL-Photo** (password `printphoto`); your home Wi-Fi also works if the bridge is on it.

| Setting | Value |
|---|---|
| FTP mode | FTP (not FTPS or SFTP) |
| Address | **192.168.4.1** on BTL-Photo (or the bridge's home address, shown on its page) |
| Port | 21 |
| Passive mode | Enable |
| Proxy | Disable |
| Login | user `btl`, password `print` (change them on the bridge's page) |
| Target folder | Root folder |

Then in **FTP transfer settings**: Automatic transfer **Disable**, Transfer with SET **Enable**, and send **JPEG** only. Press **Playback**, pick a photo, press **SET**.

On the BTL-Photo network the address never changes. If you use your home Wi-Fi instead, reserve the bridge's IP address in your router.

## Printing over USB

Over Wi-Fi the SELPHY reads photo data slowly. Plugging it into the bridge by USB starts prints sooner.

**Wiring:** board port **USB** &rarr; USB-C to USB-A adapter &rarr; USB-A to USB-C cable &rarr; printer. Power the board from its **UART/COM** port.

Three things have to be right:

1. **5 V on the board's USB port.** Bridge the two small **OTG** solder pads on the back of the board. After that, never plug that port into a computer or charger.
2. **The right cable.** The SELPHY only turns on its USB connection when the cable tells it a computer is attached. That signal is a small resistor inside the USB-C plug of a proper USB-A to USB-C cable, and cheap cables often leave it out. Test the cable on a computer first: the printer should show up in Device Manager.
3. **Not a USB-C to USB-C cable.** The SELPHY's port can act as a host itself (for flash drives and cameras), so with C-to-C both sides try to be in charge.

The bridge's page shows "SELPHY CP1500 (USB cable)" when it's connected, and **Check the printer over USB** asks the printer for its status without printing. **USB diagnostics** shows what the board sees on its USB port.

## Label and receipt printers (black and white)

Plug a thermal **label printer** (Rollo, RONGTA and most cheap 4x6 printers) or a **receipt printer** into the USB port instead of the SELPHY, and the bridge prints your photos on it as black-and-white labels:

- about a second per print and a couple of cents per label, and every print is a sticker
- grays become dot patterns (dithering): **Smooth** (Floyd-Steinberg) or **Retro** (Atkinson)
- photos are turned sideways when that fills the label better
- thermal prints fade with heat, sunlight and time, so they're for fun prints, not keepsakes

Set it up in the **Label printer** card on the bridge's page: the printer's language (TSPL, ZPL or ESC/POS), the label size and the resolution. Then press **Print a test label**. If it comes out blank or as garbage, try another language. Receipt printers use the paper's printable width: 1.9 in for 58 mm paper, 2.8 in for 80 mm.

### Two printers at once: picking with stars

With a SELPHY on this bridge and a label printer on a second board running the [BTL Print Bridge](https://github.com/BTLtech1/esp32-label-printer-bridge), each photo can go to either printer or both. Set the label bridge's Wi-Fi to this bridge's network (BTL-Photo); the photo bridge then lists it in its **Label printer** card with a button to choose it. A label bridge is never used until you choose it there, so a label printer that happens to be on the same Wi-Fi (one you use for shipping labels, say) is left alone.

On the camera, rate the photo before pressing SET:

| Rating | Prints on |
|---|---|
| 3&#9733; | the label printer |
| 4&#9733; | the SELPHY |
| 5&#9733; | both |
| anything else | the default (bridge page or the touchscreen's **Print on**) |

"Both" needs the whole photo in memory, which works for the camera's smaller JPEG sizes (S1, S2). A full-size JPEG prints on the SELPHY only.

## Your website on prints

Turn on **Put this in the corner of prints** in Print settings and type your website (up to 40 characters). It prints in the bottom-right corner of the photo as you see it, as white letters with a black outline and a soft gray edge so it reads on light and dark photos, on both SELPHY prints and labels. If borderless printing trims it, choose a small **Gap from the corner**.

Turn it on and off without the page:

- **Print from a computer or phone**: the **Print photos from this device** card on the bridge's page takes one or more JPEGs and a number of copies, and prints them with the same settings as camera photos.
- **Print from a computer's own Print button** (new, still being tested): the bridge passes a computer's print jobs straight through to the SELPHY, so the printer can stay on the bridge's Wi-Fi all the time. The address to add in Windows is shown in the **Print from a computer's own Print button** card. It works with the printer on Wi-Fi, not on the USB cable.
- **BOOT button** on the board: **1 click** = ink and paper left, shown on the board's light. The ink count is a color held for 2 seconds, then blinks: the color is the tens (red = under 10, orange = 10s, yellow = 20s, green = 30s, cyan = 40s, blue = 50s, purple = 60 or more) and each blink is one more. So orange then 4 blinks = 14. Ink comes first; a fast red flicker means none left. Then two white flashes, then paper: green = 5 sheets or more, purple = under 5, a fast purple flicker = none. **2 clicks** = corner text on/off (green for on, red for off). Which printer photos go to is only changed on the bridge's page, never by the button. **Hold 5 seconds** = remove the page password (white).
- **Touchscreen:** **Website** button in Settings.

## Touchscreen (optional)

A 2.8" touchscreen on the bridge shows what it's doing without opening the web page:

- **READY / RECEIVING / PRINTING / TEST MODE / NO PRINTER**, plus how many photos are waiting
- a preview of the photo being printed, with the color settings applied
- **ink and paper left** (the bridge counts prints, because the SELPHY doesn't report them)
- **Settings:** warmth, contrast and color by touch, plus **New ink** and **Paper loaded** (tap twice to confirm)

The screen turns off after 3 minutes with nothing happening and wakes on a touch or a new photo. With no screen connected, the bridge works exactly the same.

**Wiring** (screen pin &rarr; ESP32-S3 GPIO). The touch pins share the screen's SPI wires.

| Screen | GPIO | | Screen | GPIO |
|---|---|---|---|---|
| VCC | 3V3 | | SDO (MISO) | 13 |
| GND | GND | | LED | 21 |
| CS | 10 | | T_CLK | 12 |
| RESET | 14 | | T_CS | 8 |
| DC | 9 | | T_DIN | 11 |
| SDI (MOSI) | 11 | | T_DO | 13 |
| SCK | 12 | | T_IRQ | 7 |

The first time it starts, the screen asks you to tap three crosses so it knows where your touches land. To redo that later, use **Redo screen touch setup** on the bridge's page or **Touch setup** in the screen's settings.

## Small OLED (optional)

A 0.96" or 1.3" I2C OLED (128x64, SSD1306 or SH1106) shows the two numbers that matter in the field, **ink left** and **paper left**, with one status line on top (READY, PRINTING, OUT OF PAPER...). Low counts blink. Wire it to **SDA = GPIO 4, SCL = GPIO 5**, VCC to 3V3, GND to GND; the bridge finds it by itself. It dims after 10 quiet minutes so the picture doesn't burn in.

## Keeping it safe and up to date

- **Page password:** set one under **Page password** on the bridge's page (user name `btl`). Without it, anyone on the bridge's Wi-Fi can change settings or print. Forgot it? Hold the board's **BOOT** button for 5 seconds to remove it.
- **Change the default passwords** (`printphoto` for BTL-Photo, `print` for the camera login) before using it around other people. They're printed in these instructions, and the page warns you while they're still in use.
- **Power loss:** photos waiting in the queue are saved to the board's flash and print when power comes back. A photo that was already going to the printer when the power dropped isn't saved, but it's still on the camera's card, so send it again with SET.
- **Updating without a cable:** **Update firmware** on the bridge's page. With home Wi-Fi and internet, press **Check for update**, then **Install**. In the field, upload the `btl-photo-bridge-x.y.z.bin` file (not `-full.bin`) from your phone. Settings, counters and waiting photos are kept.
- **Trying new fixes early (optional):** tick **Get test versions** under **Update firmware**, and **Check for update** offers test versions too. They may have bugs. **Go back to** returns to the released version.
- **More than one Wi-Fi:** **Wi-Fi networks** on the bridge's page keeps up to five (home, a travel router, a phone hotspot), and the bridge joins the strongest one it finds when it starts. If it loses Wi-Fi, it looks again now and then, but never while a photo is being sent or printed.
- **Ink and paper counts reset by themselves:** when the printer says OUT OF PAPER or INK USED UP and then prints again after you refill, the count starts over (it assumes a full stack of paper). Turn it off in Print settings if you'd rather do it by hand.
- **Why it stopped:** when the printer reports a problem, the screen and status page say it in plain words: OUT OF PAPER, INK USED UP, PAPER JAM, COVER OPEN, NO INK CASSETTE, NO PAPER TRAY or WRONG INK OR PAPER.

## Build it yourself (Arduino IDE)

1. **Boards Manager:** install **esp32 by Espressif**, version **3.1.1**. The newer 3.3.x versions don't finish connecting USB devices yet.
2. Copy the folder `libraries/esp_new_jpeg` from this repository into your sketchbook's `libraries` folder (usually `Documents/Arduino/libraries`). It's Espressif's fast JPEG codec, precompiled for the ESP32-S3.
3. Open `btl-photo-bridge/btl-photo-bridge.ino`.
4. **Tools:** Board **ESP32S3 Dev Module**, USB CDC On Boot **Disabled**, USB Mode **Hardware CDC and JTAG**, PSRAM **OPI PSRAM**.
5. Plug in the board's **UART** port and upload.

## Troubleshooting

| Problem | Fix |
|---|---|
| Camera says it can't connect | On BTL-Photo the address is 192.168.4.1. On home Wi-Fi, check the address on the camera matches the bridge's page. |
| Camera's SET option is missing | The camera isn't connected to the bridge. Turn the camera off and on. |
| Photo is "Skipped - not a JPEG" | Set the camera to send JPEG only (RAW files can't be printed). |
| Printer not found over Wi-Fi | Connect the printer to the same Wi-Fi (on the SELPHY: Wi-Fi settings, Connection Settings, Other, Via Wireless Router). |
| USB row says "waiting for the printer" | See "Printing over USB": 5 V pads, the cable, and no C-to-C. |

## Credits

Made by [BTL](https://btlstore.com). I designed and tested this; the code was written with help from AI (Claude).

JPEG decoding and encoding use Espressif's [esp_new_jpeg](https://github.com/espressif/esp-adf-libs/tree/master/esp_new_jpeg) (precompiled, ESPRESSIF MIT License), with [TJpgDec](http://elm-chan.org/fsw/tjpgd/) by ChaN as the fallback for photos it can't handle.

The touchscreen uses the [Inter](https://rsms.me/inter/) typeface by Rasmus Andersson (SIL Open Font License 1.1), converted with `tools/make_font.py`.

## License

MIT. See `LICENSE`.
