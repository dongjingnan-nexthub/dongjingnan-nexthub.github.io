"""离线检查本项目的 MCXA153VFM AM32 Intel HEX，不连接或写入任何设备。"""
import argparse
import sys
from io import StringIO
from pathlib import Path

from intelhex import IntelHex, IntelHexError


APP = 0x4000
NAME = 0xDFE0
CONFIG = 0xE000
PACKAGES = {
    "AM32_A153VFM_CURRENT_BOOT_APP.HEX": "combined",
    "AM32_CUSTOM_A153VFM.HEX": "app",
}


def check_vector(image, addresses, start, limit, label):
    if not all(a in addresses for a in range(start, start + 8)):
        raise ValueError(f"缺少 {label} 向量表头，起点应为 0x{start:04X}")
    sp, reset = (int.from_bytes(image.tobinstr(start=a, size=4), "little")
                 for a in (start, start + 4))
    # 初始栈可以指向 SRAM/SRAMX 末尾的下一字节。
    if sp % 4 or not (0x20000000 < sp <= 0x20006000 or 0x04000000 < sp <= 0x04003000):
        raise ValueError(f"{label} 初始栈指针异常 0x{sp:08X}")
    entry = reset & ~1
    if not (reset & 1 and start + 8 <= entry < limit and
            entry in addresses and entry + 1 in addresses):
        raise ValueError(f"{label} 复位向量异常或入口处缺数据 0x{reset:08X}")
    print(f"{label} 向量表 0x{start:04X}，入口 0x{entry:04X}")


def inspect(path, expected=None, readback=None):
    with path.open("r", encoding="ascii") as f:
        lines = [line.strip() for line in f if line.strip()]
    eof = ":00000001ff"
    if not lines or lines[-1].lower() != eof or any(s.lower() == eof for s in lines[:-1]):
        raise ValueError("缺少唯一的 HEX 文件结束记录或末尾有多余数据")
    image = IntelHex(StringIO("\n".join(lines)))
    addresses = image.addresses()
    if not addresses:
        raise ValueError("HEX 中没有数据")
    if addresses[-1] >= CONFIG:
        raise ValueError(f"数据到达 0x{addresses[-1]:08X}，涉及参数区或超出本项目代码区，请核对版本")
    present = set(addresses)
    kind = "combined" if addresses[0] < APP else "app"
    if kind == "combined":
        check_vector(image, present, 0, APP, "Bootloader")
    check_vector(image, present, APP, NAME, "App")
    if PACKAGES.get(path.name.upper(), kind) != kind or (expected and kind != expected):
        raise ValueError(f"文件名或预期类型与地址布局不符，实际布局为 {kind}")
    if all(a in present for a in range(NAME, NAME + 4)):
        tag = image.tobinstr(start=NAME, size=32).split(b"\0")[0].split(b"\xff")[0]
        if tag and tag.isascii() and tag.decode("ascii").isprintable():
            print("固件标记", tag.decode("ascii"))
    print(f"布局检查通过 [{kind}]，共 {len(addresses)} 字节。请另行确认来源和板型。")
    if readback is not None:
        raw = readback.read_bytes()
        if len(raw) != CONFIG:
            raise ValueError(f"需要从 0x0000 开始的 {CONFIG} 字节读回文件")
        for addr in addresses:
            if raw[addr] != image[addr]:
                raise ValueError(f"读回不符 0x{addr:04X}，预期 {image[addr]:02X}，读到 {raw[addr]:02X}")
        print("读回一致。仅比较 HEX 内有数据的地址。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("hex", type=Path, help="工程附件中的 Intel HEX")
    parser.add_argument("--expect", choices=("combined", "app"), help="合并包 combined 或应用包 app")
    parser.add_argument("--readback", type=Path, help="可选，对比从 0x0000 读出的 0xE000 字节 BIN")
    args = parser.parse_args()
    try:
        inspect(args.hex, args.expect, args.readback)
    except (OSError, IntelHexError, ValueError) as err:
        print(f"检查失败，请暂停烧录。{err}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
