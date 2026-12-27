import argparse
import hashlib
import importlib.metadata
import subprocess
import sys
import os
import time
import traceback

REQUIRED = [
    "python-can",
    "can-isotp",
    "udsoncan",
    "libusb-package",
    "pyusb",
    "gs-usb",
    "cxxheaderparser",
]

def is_installed(pkg):
    try:
        importlib.metadata.version(pkg)
        return True
    except importlib.metadata.PackageNotFoundError:
        return False

missing = [pkg for pkg in REQUIRED if not is_installed(pkg)]
if missing:
    print(f"Installing packages: {', '.join(missing)}")
    subprocess.check_call([sys.executable, "-m", "pip", "install", *missing])

import can
import isotp
import libusb_package
import udsoncan
from cxxheaderparser.simple import parse_file
from udsoncan import CommunicationType, DataIdentifier, MemoryLocation, Routine
from udsoncan.client import Client
from udsoncan.configs import default_client_config
from udsoncan.connections import PythonIsoTpConnection
from udsoncan.exceptions import NegativeResponseException, TimeoutException
from udsoncan.services import (
    CommunicationControl as CC,
    DiagnosticSessionControl as DSC,
    ECUReset,
)

CONSTANTS_H = os.path.join(os.path.dirname(os.path.abspath(__file__)), "src", "constants.h")
constants = {v.name.format(): v.value for v in parse_file(CONSTANTS_H).namespace.variables}


def read_constant(name):
    if name not in constants:
        sys.exit(f"ERROR: {name} not found in {CONSTANTS_H}")

    expression = []
    for token in constants[name].tokens:
        if token.value in constants:
            expression.append(str(read_constant(token.value)))
        elif token.value == "/":
            expression.append("//")
        else:
            expression.append(token.value.rstrip("uUlL"))
    return eval(" ".join(expression))


BASE_ID = read_constant("UDS_BASE_ID")
MAX_DEVICES = read_constant("UDS_MAX_DEVICES")

FUNC_ID = read_constant("UDS_FUNC_ID")
PRINT_BASE_ID = read_constant("CAN_PRINT_BASE_ID")

APPLICATION_BASE = read_constant("APPLICATION_BASE")
CHECK_INTEGRITY = 0x0202
STATUS_CORRECT = bytes([read_constant("STATUS_CORRECT")])
BOOT_TIME = 0.5
BOOT_TIMEOUT = 5.0
BOOT_HOLD_TIME = 1.0
BOOT_HOLD_PERIOD = 0.05

TESTER_PRESENT_REQUEST  = b"\x02\x3E\x00"
TESTER_PRESENT_RESPONSE = b"\x02\x7E\x00"
TESTER_PRESENT_NO_RESPONSE = b"\x02\x3E\x80"
TESTER_PRESENT_PERIOD = 2.0
DISCOVERY_WINDOW = 0.5
PROGRESS_STEP = 5

NORMAL_MSGS = CommunicationType(subnet=CommunicationType.Subnet.node, normal_msg=True)

class AsciiDid(udsoncan.DidCodec):
    def decode(self, payload):
        return payload.decode("ascii", errors="replace").rstrip("\x00 ")

    def __len__(self):
        raise udsoncan.DidCodec.ReadAllRemainingData


CLIENT_CONFIG = {
    **default_client_config,
    "standard_version": 2013,
    "data_identifiers": {DataIdentifier.SystemNameOrEngineType: AsciiDid},
    "request_timeout": 30,
}


bus = None
notifier = None


def open_bus(bitrate):
    dll_dir = os.path.dirname(libusb_package.get_library_path())
    os.environ["PATH"] = dll_dir + os.pathsep + os.environ["PATH"]

    try:
        return can.Bus(interface="gs_usb", channel=0, index=0, bitrate=bitrate)
    except Exception as e:
        sys.exit(f"ERROR: could not open gs_usb adapter: {type(e).__name__}: {e}")


def open_firmware(path):
    try:
        with open(path, "rb") as fh:
            image = fh.read()
    except OSError as e:
        raise SystemExit(f"ERROR: cannot read {path}: {e.strerror}")
    if not image:
        raise SystemExit(f"ERROR: {path} is empty")
    return image

def resp_id_from_req(req_id: int) -> int:
    return req_id ^ MAX_DEVICES


def tester_present_msg(data=TESTER_PRESENT_REQUEST, arbitration_id=FUNC_ID):
    return can.Message(arbitration_id=arbitration_id, data=data, is_extended_id=True)


def build_client(node_id, functional=False):
    txid = FUNC_ID if functional else node_id
    rxid = resp_id_from_req(node_id)

    mode = isotp.AddressingMode.Normal_29bits
    addr = isotp.Address(mode, txid=txid, rxid=rxid)
    stack = isotp.NotifierBasedCanStack(bus, notifier, address=addr)

    return Client(PythonIsoTpConnection(stack), config=CLIENT_CONFIG)


def discover():
    reader = can.BufferedReader()
    notifier.add_listener(reader)

    node_ids = {resp_id_from_req(id): id for id in range(BASE_ID, BASE_ID + MAX_DEVICES)}
    answers = {}

    try:
        # A reply left over from an earlier run would look like a second node.
        time.sleep(0.1)
        while reader.get_message(timeout=0) is not None:
            pass

        bus.send(tester_present_msg())
        deadline = time.monotonic() + DISCOVERY_WINDOW

        while (remaining := deadline - time.monotonic()) > 0:
            msg = reader.get_message(timeout=remaining)
            if msg is None:
                break

            node_id = node_ids.get(msg.arbitration_id)
            if node_id is not None and msg.data[:3] == TESTER_PRESENT_RESPONSE:
                answers[node_id] = answers.get(node_id, 0) + 1
    finally:
        notifier.remove_listener(reader)

    return dict(sorted(answers.items()))


def find_name_by_id(node_id):
    with build_client(node_id) as phys:
        try:
            return phys.read_data_by_identifier_first(DataIdentifier.SystemNameOrEngineType)
        except TimeoutException as e:
            raise RuntimeError(f"node {node_id:#06x}: no response") from e


def format_ids(node_ids):
    return ", ".join(f"{node_id:#06x}" for node_id in node_ids)


def find_id_by_name(name):
    answers = discover()

    conflicts = [node_id for node_id, count in answers.items() if count > 1]
    if conflicts:
        raise RuntimeError(f"cannot check names, ID conflict on {format_ids(conflicts)}")

    names = {node_id: find_name_by_id(node_id) for node_id in answers}
    matches = [node_id for node_id, node_name in names.items() if node_name == name]

    if not matches:
        found = ", ".join(names.values()) or "none"
        raise RuntimeError(f"no node named {name!r} (found: {found})")

    if len(matches) > 1:
        raise RuntimeError(f"name conflict: {name!r} is used by {format_ids(matches)}")

    return matches[0]


def print_nodes():
    answers = discover()
    if not answers:
        print("No devices found")
        return
    print(f"{'ID':<6}  Name")
    for node_id, count in answers.items():
        print(f"{node_id:#06x}  {find_name_by_id(node_id) if count == 1 else 'ID conflict'}")


def check_answers(node_id, count):
    if count == 0:
        raise RuntimeError(f"node {node_id:#06x} did not respond to discovery")
    if count > 1:
        raise RuntimeError(f"ID conflict: {count} nodes answered on {node_id:#06x}")


def pre_programming(node_id):
    with build_client(node_id, functional=True) as func:
        with func.suppress_positive_response:
            func.change_session(DSC.Session.extendedDiagnosticSession)
            func.communication_control(CC.ControlType.disableRxAndTx, NORMAL_MSGS)


def wait_for_bootloader(client):
    deadline = time.monotonic() + BOOT_TIMEOUT
    time.sleep(BOOT_TIME)
    while time.monotonic() < deadline:
        try:
            client.change_session(DSC.Session.programmingSession)
            return
        except TimeoutException:
            pass
    raise RuntimeError("bootloader did not start")


def enter_bootloader(client):
    client.change_session(DSC.Session.extendedDiagnosticSession)
    client.change_session(DSC.Session.programmingSession)
    wait_for_bootloader(client)


def erase_memory(client, location):
    client.start_routine(
        Routine.EraseMemory,
        bytes([location.alfid.get_byte_as_int()]) +
        location.get_address_bytes() +
        location.get_memorysize_bytes()
    )


def print_progress(percent):
    bar = "#" * (percent // PROGRESS_STEP)
    print(f"\rUploading [{bar:<{100 // PROGRESS_STEP}}] {percent:3}%", end="", flush=True)


def request_download(client, location, image):
    response = client.request_download(location)
    block_size = response.service_data.max_length - 2  # service ID and sequence counter

    shown = 0
    print_progress(shown)
    for number, offset in enumerate(range(0, len(image), block_size), start=1):
        block = image[offset:offset + block_size]
        client.transfer_data(number & 0xFF, block)

        percent = (offset + len(block)) * 100 // len(image)
        if percent >= shown + PROGRESS_STEP:
            shown = percent // PROGRESS_STEP * PROGRESS_STEP
            print_progress(shown)
    print()

    client.request_transfer_exit()


def check_integrity(client, image):
    response = client.start_routine(CHECK_INTEGRITY, hashlib.sha256(image).digest())
    if response.service_data.routine_status_record != STATUS_CORRECT:
        raise RuntimeError("SHA-256 mismatch, the application was not installed")


def programming(node_id, image):
    location = MemoryLocation(APPLICATION_BASE, len(image), address_format=32, memorysize_format=32)

    with build_client(node_id) as client:
        enter_bootloader(client)
        erase_memory(client, location)
        request_download(client, location, image)
        check_integrity(client, image)


def reset(node_id):
    with build_client(node_id) as client:
        client.ecu_reset(ECUReset.ResetType.hardReset)


def post_programming(node_id):
    with build_client(node_id, functional=True) as func:
        with func.suppress_positive_response:
            func.communication_control(CC.ControlType.enableRxAndTx, NORMAL_MSGS)
            func.change_session(DSC.Session.defaultSession)


def run(node_id, image):
    """Program the only node on node_id."""
    check_answers(node_id, discover().get(node_id, 0))
    print(f"Programming node {node_id:#06x} ({find_name_by_id(node_id)})")

    task = bus.send_periodic(tester_present_msg(TESTER_PRESENT_NO_RESPONSE), TESTER_PRESENT_PERIOD)
    try:
        pre_programming(node_id)
        programming(node_id, image)

        # TesterPresent would hold the node in its bootloader after the reset
        task.stop()
        reset(node_id)
        print("Done")
    finally:
        task.stop()
        post_programming(node_id)


def check_in_bootloader(client):
    client.change_session(DSC.Session.extendedDiagnosticSession)
    try:
        client.communication_control(CC.ControlType.enableRxAndTx, NORMAL_MSGS)
    except NegativeResponseException as e:  # only the bootloader supports it
        raise RuntimeError("the application started again") from e
    client.change_session(DSC.Session.defaultSession)


def enter_recovery(node_id):
    with build_client(node_id) as client:
        # The programming session ends without a tester, and the application starts again.
        # A node held during its boot window stays in its bootloader.
        enter_bootloader(client)
        client.ecu_reset(ECUReset.ResetType.hardReset)

        task = bus.send_periodic(tester_present_msg(TESTER_PRESENT_NO_RESPONSE, node_id), BOOT_HOLD_PERIOD)
        time.sleep(BOOT_HOLD_TIME)
        task.stop()

        check_in_bootloader(client)


def recovery(targets):
    """Put the given nodes, or all of them, into recovery mode until their next reset."""
    node_ids = [find_id_by_name(target) if isinstance(target, str) else target for target in targets]
    answers = discover()
    if not targets and not answers:
        raise RuntimeError("no devices found")

    failed = []
    for node_id in node_ids or answers:
        try:
            check_answers(node_id, answers.get(node_id, 0))
            enter_recovery(node_id)
            print(f"{node_id:#06x}  {find_name_by_id(node_id)} is in recovery mode")
        except (NegativeResponseException, TimeoutException, RuntimeError) as e:
            print(f"{node_id:#06x}  {e}", file=sys.stderr)
            failed.append(node_id)

    if failed:
        raise RuntimeError(f"not in recovery mode: {format_ids(failed)}")


def monitor():
    """Show the nodes' CAN.print() text line by line until Ctrl+C."""
    reader = can.BufferedReader()
    notifier.add_listener(reader)

    node_ids = {PRINT_BASE_ID + number: BASE_ID + number for number in range(MAX_DEVICES)}
    unfinished = dict.fromkeys(node_ids.values(), b"")

    try:
        while True:
            msg = reader.get_message(timeout=DISCOVERY_WINDOW)
            node_id = node_ids.get(msg.arbitration_id) if msg else None
            if node_id is None:
                continue

            *lines, unfinished[node_id] = (unfinished[node_id] + msg.data).split(b"\n")
            for line in lines:
                print(f"{node_id:#06x}  {line.decode(errors='replace').rstrip()}", flush=True)
    except KeyboardInterrupt:
        pass


def recovery_target(text):
    key, _, value = text.partition("=")
    if key.upper() == "ID":
        return int(value, 0)
    if key.upper() == "NAME" and value:
        return value
    raise argparse.ArgumentTypeError(f"expected ID=0x4001 or NAME=NODE_0, not {text!r}")


def main():
    global bus, notifier

    parser = argparse.ArgumentParser()
    parser.add_argument("-v", action="store_true", help="Verbose")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("-l", action="store_true", help="List nodes")
    group.add_argument("-m", action="store_true", help="Monitor: show CAN.print() text until Ctrl+C")
    group.add_argument("-i", metavar="ID", type=lambda x: int(x, 0), help="Node ID")
    group.add_argument("-n", metavar="NAME", help="Node name, e.g. NODE_0")
    group.add_argument("-r", metavar="ID=0x4001 or NAME=NODE_0", nargs="*", type=recovery_target, help="Recovery mode: hold nodes in their bootloader (default: all nodes)")
    parser.add_argument("-f", metavar="FILENAME", help="RP2350 firmware image (.bin)")
    parser.add_argument("-b", metavar="BITRATE", type=int, default=1_000_000, help="CAN bitrate in bit/s (default: %(default)s)")
    args = parser.parse_args()

    if (args.i is not None or args.n is not None) and args.f is None:
        parser.error("missing -f")

    image = open_firmware(args.f) if args.f is not None else None

    try:
        bus = open_bus(args.b)
        notifier = can.Notifier(bus, [can.Printer()] if args.v else [])

        if args.l:
            print_nodes()
        elif args.m:
            monitor()
        elif args.r is not None:
            recovery(args.r)
        else:
            run(args.i if args.i is not None else find_id_by_name(args.n), image)
        return 0
    except NegativeResponseException as e:
        print(f"ERROR: negative response: {e}", file=sys.stderr)
    except TimeoutException as e:
        print(f"ERROR: timeout: {e}", file=sys.stderr)
    except RuntimeError as e:
        print(f"ERROR: {e}", file=sys.stderr)
    except Exception:
        traceback.print_exc()
    finally:
        if notifier is not None:
            notifier.stop()
        if bus is not None:
            bus.shutdown()
    return 1


if __name__ == "__main__":
    sys.exit(main())
