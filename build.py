from pathlib import Path
import subprocess
import sys


def main():
    ROOT = Path(__file__).resolve().parent
    SETUP:Path=ROOT / "setup.py"

    command = [sys.executable,str(SETUP),"build_ext","--inplace","--compiler=mingw32"]
    return subprocess.call(command, cwd=ROOT)


if __name__ == "__main__":
    raise SystemExit(main())
