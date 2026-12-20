# SPDX-License-Identifier: AGPL-3.0-or-later
"""Local SoftSIM profile configuration for a separate lab checkout. Never uploads."""
import argparse
import os
from pathlib import Path
import re

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="File with one profile in hex")
    parser.add_argument("--save", action="store_true", help="Create a local profile outside the project")
    args = parser.parse_args()
    with args.source.open("rb") as stream:
        line = stream.read(515)
    data = line.removesuffix(b"\n").removesuffix(b"\r")
    if not re.fullmatch(rb"(?:[a-fA-F0-9]{2}){1,256}", data) or not data.strip(b"0"):
        parser.error("Expected one nonzero profile in hex, at most 512 characters")
    if args.save:
        folder = Path.home() / ".cellshift"
        folder.mkdir(mode=0o700, exist_ok=True)
        if folder.is_symlink() or Path.cwd().resolve() == folder.resolve():
            parser.error("Use a private home directory")
        target = folder / "profile.txt"
        try:
            fd = os.open(target, os.O_EXCL | os.O_CREAT | os.O_WRONLY, 0o600)
        except FileExistsError:
            parser.error("Local profile already exists. No overwrite performed.")
        with os.fdopen(fd, "wb") as stream:
            stream.write(data + b"\n")
        print("Saved locally to ~/.cellshift/profile.txt")
    print("Hex format OK. No network validation or device upload.")

if __name__ == "__main__":
    main()
