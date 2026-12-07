from pathlib import Path
from hashlib import sha256
from shutil import copy2
from zipfile import ZipFile, ZIP_DEFLATED

build=Path("C:/Temp/omr342-1130-tft")
out=build/"out"
release=Path("work/release342")
assert "TFT342 EXPORT COMPLETE" in (build/"build-console.txt").read_text()
assert "All user specified timing constraints are met." in (out/"integrated_timing.rpt").read_text()
def hashfile(p):
    return sha256(p.read_bytes()).digest()
for name in ("omr_with_accel.bit","omr_with_accel.hdf"):
    copy2(out/name,release/"hardware"/name)
for name in ("integrated_timing.rpt","integrated_utilization.rpt"):
    copy2(out/name,release/"reports"/name)
with ZipFile(release/"hardware/omr_with_accel.hdf") as hdf:
    bit=next(n for n in hdf.namelist() if n.endswith(".bit"))
    assert sha256(hdf.read(bit)).digest()==hashfile(release/"hardware/omr_with_accel.bit")
    init=next(n for n in hdf.namelist() if n.endswith("ps7_init.tcl"))
    (release/"hardware/ps7_init.tcl").write_bytes(hdf.read(init))
assert b"OMR six-subject v3.4.2" in (release/"hardware/OMR_state_change_app.elf").read_bytes()
with ZipFile("outputs/OMR-six-subject-v3.4.1.zip") as previous:
    files={name:release/name for name in previous.namelist()}
archive=Path("outputs/OMR-six-subject-v3.4.2.zip")
with ZipFile(archive,"w",ZIP_DEFLATED,compresslevel=7) as z:
    for name,p in sorted(files.items()):
        z.write(p,name)
with ZipFile(archive) as z:
    assert z.testzip() is None and set(z.namelist())==set(files)
    assert all(z.read(n)==p.read_bytes() for n,p in files.items())
print("Package verified",len(files),"files",archive.stat().st_size,"bytes")
