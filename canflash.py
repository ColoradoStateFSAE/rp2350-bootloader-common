import argparse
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
from udsoncan import CommunicationType, DataIdentifier, Response
from udsoncan.client import Client
from udsoncan.configs import default_client_config
from udsoncan.connections import PythonIsoTpConnection
from udsoncan.exceptions import NegativeResponseException, TimeoutException
from udsoncan.services import (
    CommunicationControl as CC,
    DiagnosticSessionControl as DSC,
    TesterPresent,
)

BASE_ID = 0x4000
MAX_DEVICES = 16

FUNC_ID = 0x7DF


def single_frame(message):
    payload = message.get_payload()
    return bytes([len(payload)]) + payload


_request = TesterPresent.make_request()
TESTER_PRESENT_REQUEST  = single_frame(_request)
TESTER_PRESENT_RESPONSE = single_frame(
    Response(TesterPresent, Response.Code.PositiveResponse,
    data=bytes([_request.subfunction]))
)
TESTER_PRESENT_PERIOD = 2.0
DISCOVERY_WINDOW = 0.5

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

def response_id_from_request(request_id: int) -> int:
    return request_id ^ MAX_DEVICES


def tester_present_msg():
    return can.Message(arbitration_id=FUNC_ID, data=TESTER_PRESENT_REQUEST, is_extended_id=True)


def build_client(node_id, functional=False):
    txid = FUNC_ID if functional else node_id
    rxid = response_id_from_request(node_id)

    mode = isotp.AddressingMode.Normal_29bits
    addr = isotp.Address(mode, txid=txid, rxid=rxid)
    stack = isotp.NotifierBasedCanStack(bus, notifier, address=addr)

    return Client(PythonIsoTpConnection(stack), config=CLIENT_CONFIG)


def discover():
    """How many nodes answered on each ID, for the IDs that answered."""
    reader = can.BufferedReader()
    notifier.add_listener(reader)

    node_ids = {response_id_from_request(id): id for id in range(BASE_ID, BASE_ID + MAX_DEVICES)}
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


def find_id_by_name(name):
    """The ID of the only node called name."""
    answers = discover()
    conflicts = [node_id for node_id, count in answers.items() if count > 1]
    if conflicts:
        raise RuntimeError(f"cannot check names, ID conflict on {', '.join(f'{i:#06x}' for i in conflicts)}")

    names = {node_id: find_name_by_id(node_id) for node_id in answers}
    ids = [node_id for node_id in names if names[node_id] == name]
    if not ids:
        raise RuntimeError(f"no node named {name!r} (found: {', '.join(names.values()) or 'none'})")
    if len(ids) > 1:
        raise RuntimeError(f"name conflict: {name!r} is used by {', '.join(f'{i:#06x}' for i in ids)}")
    return ids[0]


def pre_programming(node_id):
    with build_client(node_id, functional=True) as func:
        with func.suppress_positive_response:
            func.change_session(DSC.Session.extendedDiagnosticSession)
            func.communication_control(CC.ControlType.disableRxAndTx, NORMAL_MSGS)


def print_nodes():
    answers = discover()
    if not answers:
        print("No devices found")
        return
    print(f"{'ID':<6}  Name")
    for node_id, count in answers.items():
        print(f"{node_id:#06x}  {find_name_by_id(node_id) if count == 1 else 'ID conflict'}")


def programming(node_id, image):
    with build_client(node_id) as client:
        client.change_session(DSC.Session.extendedDiagnosticSession)
        client.change_session(DSC.Session.programmingSession)

def post_programming(node_id):
    with build_client(node_id, functional=True) as func:
        with func.suppress_positive_response:
            func.communication_control(CC.ControlType.enableRxAndTx, NORMAL_MSGS)
            func.change_session(DSC.Session.defaultSession)


def run(node_id, image):
    """Program the only node on node_id."""
    count = discover().get(node_id, 0)
    if count == 0:
        raise RuntimeError(f"node {node_id:#06x} did not respond to discovery")
    if count > 1:
        raise RuntimeError(f"ID conflict: {count} nodes answered on {node_id:#06x}")
    print(f"Programming node {node_id:#06x} ({find_name_by_id(node_id)})")

    task = bus.send_periodic(tester_present_msg(), TESTER_PRESENT_PERIOD)
    try:
        pre_programming(node_id)
        programming(node_id, image)
        time.sleep(1.0)
    finally:
        # post_programming(node_id)
        task.stop()


def main():
    global bus, notifier

    parser = argparse.ArgumentParser()
    parser.add_argument("-v", action="store_true", help="Verbose")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("-l", action="store_true", help="List nodes")
    group.add_argument("-i", metavar="ID", type=lambda x: int(x, 0), help="Node ID")
    group.add_argument("-n", metavar="NAME", help="Node name, e.g. NODE_0")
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
