# AI-Fx580VNX V8 USB_FIX1 prototype sourcing

The files and simulation refer to upstream revision [`34ed839`](https://github.com/ThVerstappen/AI-Fx580VNX/commit/34ed839c4199434b2c309551e688299fa98666de). The project has public manufacturing files for the replacement board. The public listings checked did not establish a Vietnamese seller with stock of that exact revision. [Chợ Tốt search](https://www.chotot.com/mua-ban?q=AI-Fx580VNX)

## Fabrication files

- **PCB.** Upload [`FX580_V8_USB_FIX1_GERBER.zip`](../GOI_GERBER_FX580_V8_USB_FIX1_5PCB/FX580_V8_USB_FIX1_GERBER.zip) as-is. The specification is four-layer FR-4, 0.8 mm thick, ENIG, 65.100 × 132.777 mm, with eight cutouts. The hardware review leaves fitted-panel compatibility, USB performance, and other bench checks open. [V8 fabrication notes](../GOI_GERBER_FX580_V8_USB_FIX1_5PCB/README_V8_USB_FIX1.md) · [Hardware review](../Hardware/FX580_Main_EPD_LAYOUT_V8/USB_FIX1_REPORTS/REVIEW_USB_FIX1.md)
- **Full assembly.** Use the [71-part BOM](../Hardware/FX580_Main_EPD_LAYOUT_V8/assembly/BOM_JLCPCB_V8_USB_FIX1.csv) and [placement file](../Hardware/FX580_Main_EPD_LAYOUT_V8/assembly/CPL_JLCPCB_V8_USB_FIX1.csv). All 71 listed placements are on the top side. The screen and battery are separate.
- **Partial assembly.** The author’s six-part option places J4, L1, L2, Q3, U2, and U3 on each selected board. The remaining 65 include 25 capacitors, 29 resistors, and 11 other components, including the ESP32-S3, TCA8418 keypad controller, USB-C port, and microSD socket. The partial-assembly stencil has reliefs for the parts installed at the factory. [Six-part instructions](../GOI_LAP_6_LINH_KIEN_FX580_V8_USB_FIX1_2BO) · [65-part stencil notes](../GOI_STENCIL_FX580_V8_USB_FIX1_65PARTS)

## Điện Tử Tương Lai calculator

Indicative totals in Vietnamese đồng, checked 2026-12-21. The calculator successfully parsed the official Gerber, rounded the outline to 65 × 133 mm, and returned the same result for the exact dimensions. The estimates used 4 layers, 0.8 mm FR-4, ENIG, and the shop’s default international shipping to its location. Domestic delivery was outside these estimates, and the stackup remains subject to factory confirmation. [Shop calculator](https://dientutuonglai.com/bao-gia-pcb)

| PCB quantity | Bare PCBs | Bare PCBs and one standard top-side stencil |
|---:|---:|---:|
| 5 | 2,430,325 ₫ | 3,320,389 ₫ |
| 10 | 2,612,585 ₫ | 3,621,449 ₫ |
| 15 | 2,913,645 ₫ | 3,922,509 ₫ |
| 20 | 3,219,325 ₫ | 4,228,189 ₫ |

The calculator rejected quantities of one and two. For five boards, a 100 × 170 mm top-side stencil returned a total of 3,224,489 ₫. That figure prices the stencil size, with the partial-assembly relief design still subject to a separate CAM review. The 2–3 day fabrication option returned 5,369,965 ₫ for five bare boards. Lead-free HASL returned 1,826,755 ₫ for five, with the project specifying ENIG.

Selecting top-side SMT for two or five boards returned the bare-board total with no components itemized. Parts sourcing and labor still need a supplier quote. Request separate prices for five PCBs with six parts fitted to two boards, five PCBs with all parts fitted to two boards, and five fully populated boards. [Manual quote form](https://dientutuonglai.com/dat-hang-theo-yeu-cau-3)

## JLCPCB comparison

Published catalog prices and Standard PCBA setup, stencil, and feeder charges gave a budgeting subtotal of about **US$119 for two fully populated boards** or **US$166 for five**. Those subtotals precede bare PCB fabrication, additional inspection or fixtures, shipping, and tax. JLCPCB lists a 70 mm minimum dimension for Standard PCBA. Ask it to confirm removable rails for the 65.1 mm width. [Standard PCBA fees](https://jlcpcb.com/help/article/pcb-assembly-price) · [Assembly capabilities](https://jlcpcb.com/capabilities/pcb-assembly-capabilities)

The catalog showed no immediate stock for the specified display connector, J4, or the 47 µH inductor, L2, at the time checked. Confirm availability and any proposed substitution with the supplier before production. [J4](https://jlcpcb.com/partdetail/C202112) · [L2](https://jlcpcb.com/partdetail/C3220812) · [Quote page](https://cart.jlcpcb.com/quote)
