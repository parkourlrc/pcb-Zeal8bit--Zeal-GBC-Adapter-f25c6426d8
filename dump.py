import argparse
import serial

DEFAULT_BAUDRATE = 57600

# Define the parameters for the program
parser = argparse.ArgumentParser(
                prog='dump.py',
                description='Read and dump cartridge saves or ROMs from Zeal 8-bit Computer to a file'
            )
parser.add_argument('-o', dest='outfile', help='Output file name', required=True)
parser.add_argument('-d', dest='ttynode', help='UART device node, e.g. /dev/ttyUSB0', required=True)
parser.add_argument('-v', '--verbose', dest='verbose', help='Enable verbose mode', required=False, action='store_true')
parser.add_argument('-b', dest='baudrate', type=int, help='Baudrate to use with the serial node', default=DEFAULT_BAUDRATE, required=False)
args = parser.parse_args()

if args.verbose:
    print("Connecting to " + args.ttynode + " with baudrate " + str(args.baudrate))


def read_exact(ser, size):
    """Read exactly `size` bytes, or as many as the peer sends before
    closing/timing out. Returns the bytes received."""
    data = b''
    while len(data) < size:
        chunk = ser.read(size - len(data))
        if not chunk:
            break
        data += chunk
    return data


# Let's have a timeout of around one second
ser = serial.Serial(args.ttynode, args.baudrate, timeout=args.baudrate)

# Create the destination file
outfile = open(args.outfile, "wb")

# We are ready, send '!' to the 8-bit computer
ser.write(b'!')

# Wait for the message containing:
# '=' character
# Total number of bytes to receive, 32-bit little endian
header = read_exact(ser, 5)

if len(header) != 5 or header[0] != ord('='):
    print("Invalid message header from the 8-bit computer: ", header)
    exit(1)

total = int.from_bytes(header[1:5], "little")

print("Receiving %d bytes..." % total)

data = read_exact(ser, total)

# Store the bytes in the file
outfile.write(data)
outfile.close()

if len(data) != total:
    print("Only %d bytes out of %d received!" % (len(data), total))
    exit(2)

print(args.outfile + " successfully dumped")
