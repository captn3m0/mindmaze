#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["kaitaistruct>=0.11"]
# ///
"""Read the internal file system of a Multimedia Viewer (.M14) or WinHelp file."""
import sys
from pathlib import Path

from ksy.viewer_filesystem import ViewerFilesystem


class MVFS:
    def __init__(self, data):
        directory = ViewerFilesystem.from_bytes(data).directory
        page = directory.root_page
        for _ in range(directory.num_levels - 1):
            page = directory.pages[page].index.first_child
        self.files = {}
        while page != -1:
            leaf = directory.pages[page].leaf
            self.files.update((e.name, e) for e in leaf.entries)
            page = leaf.next_page

    def read(self, name):
        return self.files[name].file.contents


if __name__ == "__main__":
    fs = MVFS(Path(sys.argv[1]).read_bytes())
    for name, entry in sorted(fs.files.items(), key=lambda x: x[1].ofs_file):
        print(f"{entry.ofs_file:9d} {len(fs.read(name)):8d} {name}")
