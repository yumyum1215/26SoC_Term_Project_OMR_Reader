from pathlib import Path
from hashlib import sha256
from shutil import copy2
from zipfile import ZipFile, ZIP_DEFLATED

build=Path("C:/Temp/omr34-1130-display")
out=build/"out"
release=Path("work/release34")
impl=out/"vivado/omr_with_accel.runs/impl_1"
assert "write_bitstream completed successfully" in (impl/"runme.log").read_text()
assert "All user specified timing constraints are met." in (out/"integrated_timing.rpt").read_text()
def hashfile(p):
    return sha256(p.read_bytes()).digest()
for name in ("omr_panel.v","omr_video.v"):
    source=next((release/"source/hyeonseo").rglob(name))
    imported=next((out/"vivado").rglob("imports/new/"+name))
    assert hashfile(source)==hashfile(imported)
assert hashfile(out/"omr_with_accel.bit")==hashfile(impl/"system_wrapper.bit")
copy2(impl/"system_wrapper.bit",release/"hardware/omr_with_accel.bit")
copy2(impl/"system_wrapper.sysdef",release/"hardware/omr_with_accel.hdf")
for name in ("integrated_timing.rpt","integrated_utilization.rpt"):
    copy2(out/name,release/"reports"/name)
with ZipFile(release/"hardware/omr_with_accel.hdf") as hdf:
    bit=next(n for n in hdf.namelist() if n.endswith(".bit"))
    assert sha256(hdf.read(bit)).digest()==hashfile(release/"hardware/omr_with_accel.bit")
    init=next(n for n in hdf.namelist() if n.endswith("ps7_init.tcl"))
    (release/"hardware/ps7_init.tcl").write_bytes(hdf.read(init))
assert b"OMR six-subject v3.4.0" in (release/"hardware/OMR_state_change_app.elf").read_bytes()
files={p.relative_to(release).as_posix():p for p in release.rglob("*") if p.is_file()}
archive=Path("outputs/OMR-six-subject-v3.4.0.zip")
with ZipFile(archive,"w",ZIP_DEFLATED,compresslevel=7) as z:
    for name,p in sorted(files.items()):
        z.write(p,name)
with ZipFile(archive) as z:
    assert z.testzip() is None and set(z.namelist())==set(files)
    assert all(z.read(n)==p.read_bytes() for n,p in files.items())
print("Package verified",len(files),"files",archive.stat().st_size,"bytes")
