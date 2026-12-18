"""After pio run -e simulator, run from the project root. Only uses a disposable SD."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import zipfile

program = Path(".pio/build/simulator/program").resolve()


def simulate(root, events, shot):
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_RENDER_DRIVER="software",
               CROSSPOINT_SIM_SD=str(root / "fs_"), CROSSPOINT_SIM_INPUT_SCRIPT=events,
               CROSSPOINT_SIM_SCREENSHOTS=shot)
    return subprocess.run([program], cwd=root, env=env, check=True, timeout=15,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT).stdout


def write_book(path):
    manifest = "".join(f'<item id="c{i}" href="c{i}.xhtml" media-type="application/xhtml+xml"/>'
                       for i in range(3))
    spine = "".join(f'<itemref idref="c{i}"/>' for i in range(3))
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as book:
        book.writestr("mimetype", "application/epub+zip", zipfile.ZIP_STORED)
        book.writestr("META-INF/container.xml", """
            <container xmlns="urn:oasis:names:tc:opendocument:xmlns:container" version="1.0">
            <rootfiles><rootfile full-path="package.opf" media-type="application/oebps-package+xml"/>
            </rootfiles></container>""")
        book.writestr("package.opf", f"""
            <package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="id">
            <metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
            <dc:identifier id="id">inx-test</dc:identifier><dc:title>Example</dc:title>
            <dc:language>en</dc:language><dc:creator>Test</dc:creator></metadata>
            <manifest>{manifest}</manifest><spine>{spine}</spine></package>""")
        for i in range(3):
            text = "".join(f"<p>Chapter {i}, paragraph {j}. This line exercises page layout and "
                           "progress recovery in the simulator.</p>" for j in range(48))
            book.writestr(f"c{i}.xhtml", '<html xmlns="http://www.w3.org/1999/xhtml">'
                          f'<head><title>Test</title></head><body>{text}</body></html>')


with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    sd = root / "fs_"
    sd.mkdir()
    write_book(sd / "Example.epub")
    simulate(root, "450:RIGHT;950:ENTER;1900:DOWN;2600:BACK;3300:QUIT",
             "1650:first.bmp;2400:next.bmp")
    assert (root / "first.bmp").read_bytes() != (root / "next.bmp").read_bytes()
    cache = next((sd / ".metadata/epub").iterdir())
    progress = cache / "progress.bin"
    assert struct.unpack_from("<HH", progress.read_bytes()) == (1, 1)
    (cache / "ann").mkdir(exist_ok=True)
    note = cache / "ann/preserve.txt"
    note.write_text("reader data")
    (cache / "book.bin").write_bytes(b"\xff")
    logs = simulate(root, "2100:QUIT", "1600:recovered.bmp")
    assert b"metadata cache failed, rebuilding" in logs, logs
    assert note.read_text() == "reader data"
    assert (root / "next.bmp").read_bytes() == (root / "recovered.bmp").read_bytes()
    print("Rebuilt damaged metadata, retained annotation file and restored the exact page.")
