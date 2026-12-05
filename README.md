## Gameboy (Color) cartridge adapter for Zeal 8-bit Computer

<center>
    <img src="pcb.jpg" alt="PCB final result" />
</center>

### This repository is part of [this Youtube video](https://www.youtube.com/watch?v=MxnD7FFjDEM), check it for more information and explanation about this project.

The goal of this project is to create an adapter for connecting any Gameboy or Gameboy Color cartridge to Zeal 8-bit Computer. This will offer the possibility to backup the ROM or RAM (saved data), restore the saved data or even modify the saved data in place.

This repository includes:

* A program, written in C, to communicate with the adapter. It can dump the whole ROM or the save RAM of the cartridge to a file on the Zeal 8-bit Computer or over the UART, and write a save file back to the cartridge. MBC1, MBC2, MBC3 and MBC5 cartridges are supported.
* A Python script to run on a host that will receive the data from UART and save them inside a file
* The source code to flash to the PLD (GAL16V8)
* A Kicad (v6) project for the schematics and PCB board

**DISCLAIMER: To prevent any data loss, NEVER plug or unplug the cartridges from the adapter when it is connected to a computer/board that is powered on! I am not responsible for any potential damage caused to the Gameboy cartridge when using the adapter. Use it at your own risk.**

### Requirements

To build the program you will need:

* Either the [Zeal dev environment](https://github.com/Zeal8bit/Zeal-dev-environment) (`zde`), which provides the toolchain, or SDCC 4.2+ and CMake 3.16+ with the [Zeal 8-bit OS](https://github.com/Zeal8bit/Zeal-8-bit-OS) source code, which provides the CMake helpers, the headers and the C runtime.
* python3 and its `pyserial` package (`pip3 install pyserial`) if you dump the cartridge over the UART instead of to a file.

### Build

The project now uses CMake. With the Zeal dev environment, simply run, from the `software/` directory:

```
zde cmake
```

Without it, point `ZOS_PATH` to the Zeal 8-bit OS source code and use CMake directly:

```
export ZOS_PATH=/your/path/to/Zeal-8-bit-OS
cmake -B build
cmake --build build
```

The build directory then contains `gbdump.bin`, which can be transferred to the SD/TF card with the [Zeal Disk Tool](https://github.com/Zeal8bit/ZealDiskTool) and run from Zeal 8-bit OS.

The kernel loads the program at `0x4000` and gives it 3 pages, the third one being the stack. The page at `0x8000` is left free for the cartridge mapping, so **the program must stay under 16KB**, otherwise its data would end up in the page that is remapped to the cartridge.

### Usage

The program takes a command, and options:

```
gbdump info                        show the cartridge header
gbdump rom -o <file>               dump the whole ROM to a file
gbdump ram -o <file>               dump the save RAM (SRAM) to a file
gbdump rom -d <device>             dump the ROM over a serial device
gbdump ram -d <device>             dump the save RAM over a serial device
gbdump restore -i <file> [-y]      write a save file back to the cartridge
```

Examples:

```
A:/> gbdump info
POKEMON RED
Type: 0x13 MBC3+RAM+BATTERY
ROM: 512 KB, 32 banks
RAM: 32 KB, 4 banks

A:/> gbdump ram -o A:/POKEMON.sav
...
A:/> gbdump rom -o A:/POKEMON.gb
...
A:/> gbdump restore -i A:/POKEMON.sav
Restoring 32 KB of save RAM from A:/POKEMON.sav
All the save data will be overwritten, continue? [y/N] y
Bank 1/4 written
...
Save restored and verified
```

`restore` refuses to write anything if the file size does not match the save RAM size declared in the cartridge header, and compares the cartridge RAM with the file once written.

### Supported cartridges

| Mapper | Supported | Notes |
| --- | --- | --- |
| No MBC (ROM only, ROM+RAM) | ✅ | |
| MBC1 | ✅ | 2MB and 1.1/1.2/1.5MB ROM sizes included |
| MBC2 | ✅ | 512 bytes of 4-bit save RAM |
| MBC3 | ✅ | RTC registers are not exposed |
| MBC5 | ✅ | Rumble not driven |
| MMM01, MBC6, MBC7, HuC1, HuC3, TAMA5, Pocket Camera | ❌ | Own protocol, reported as unsupported |

ROM dumps are limited to what the mapper can address: 2MB for MBC1 and MBC3, 256KB for MBC2 and 8MB for MBC5.

#### Dumping over the UART

With `-d`, the whole dump goes through the given serial device. The device name is the Zeal 8-bit OS driver name, e.g. `#SER0`:

> Close the serial monitor on the host computer before starting the script, else it will steal the characters.

Then, on the host:

```
python3 dump.py -o PKM.sav -d /dev/ttyUSB0 -b57600 -v
```

The script sends a `!` character, the computer answers with a `=` character followed by the total number of bytes to receive (32-bit little endian), then the raw data follows. The output looks like:

```
Connecting to /dev/ttyUSB0 with baudrate 57600
Receiving 32768 bytes...
PKM.sav successfully dumped
```

Note that a full 8MB ROM takes about 25 minutes at 57600 baud, dumping to a file is much faster.

## Troubleshooting

Upon execution of the binary on the Zeal 8-bit computer, you may encounter the `Get attr error` issue. This shows that the serial driver in the Zeal 8-bit OS kernel doesn't support setting attributes (raw) via `ioctl`. In that case, you should update your installation of the Zeal 8-bit OS to get the latest version of the serial driver.

## License

Distributed under the Creative Commons Zero v1.0 Universal License. See LICENSE file for more information.

You are free to use it for personal and commercial use, the boilerplate present in each file must not be removed.

The `zeal8bit.com` silkscreen present on the PCB shall be kept.

## Contact

For any suggestion or request, you can contact me at contact [at] zeal8bit [dot] com or on the Discord server https://discord.gg/UzEjwRvBBb