#!/usr/bin/env python3
#
# Copyright 2026 AUTOMATOUS.IO
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
"""
Build the release images from the firmware build output.

    python3 scripts/make-release-bin.py              # project dir defaults to firmware/
    python3 scripts/make-release-bin.py firmware

Two files go into releases/:

    automatous-io-cerbo-gx-bridge-v<version>.bin
        Everything a new board needs, merged into one image. Flash at 0x0.
        It also clears whatever the board has saved.

    automatous-io-cerbo-gx-bridge-v<version>-update.bin
        The app alone, for a board that already runs this firmware. Flash at
        0x20000. Pairing, setup and the energy total stay.

The version comes from PROJECT_VER in firmware/CMakeLists.txt and must match the
one compiled into the app. A build that predates a version bump is refused
rather than packaged under the wrong name, and so are a test build whose
switches do nothing and a build with the certificate of another product ID.

Run it in the same environment you build in (the dev container works).
"""
import json, os, re, shutil, struct, subprocess, sys

NAME = "automatous-io-cerbo-gx-bridge"
APP_OFFSET = "0x20000"
APP_DESC_OFFSET = 0x20  # After the image header and the first segment header.
APP_DESC_MAGIC = 0xABCD5432


def cmake_value(cmakelists, key):
    m = re.search(rf"set\({re.escape(key)}\s+\"?([^\")]+)\"?\)", open(cmakelists).read())
    if not m:
        sys.exit(f"{key} not found in {cmakelists}")
    return m.group(1).strip()


def app_version(app_bin):
    with open(app_bin, "rb") as f:
        f.seek(APP_DESC_OFFSET)
        desc = f.read(80)
    if struct.unpack_from("<I", desc)[0] != APP_DESC_MAGIC:
        sys.exit(f"no app description in {app_bin}")
    return desc[16:48].split(b"\0")[0].decode()


def check_certificate(app_bin, config):
    """The test certificate is compiled in and has the product ID in its name.

    An incremental build keeps the old certificate when the product ID changes.
    """
    wanted = "{}/{}".format(*(f"0x{int(config[k], 0):04X}" for k in ("CONFIG_DEVICE_VENDOR_ID", "CONFIG_DEVICE_PRODUCT_ID")))
    found = {m.decode() for m in re.findall(rb"Matter Dev DAC (0x[0-9A-F]{4}/0x[0-9A-F]{4})", open(app_bin, "rb").read())}
    if found != {wanted}:
        sys.exit(f"the build has the certificate for {', '.join(sorted(found)) or 'no device'}, not {wanted} — "
                 "run `idf.py fullclean` and build again")


def main():
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    project_dir = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(repo_root, "firmware")
    build = os.path.join(project_dir, "build")
    description = os.path.join(build, "project_description.json")
    if not os.path.isfile(description):
        sys.exit(f"no build found at {build} — run `idf.py build` first")
    project = json.load(open(description))["project_name"]

    cmakelists = os.path.join(project_dir, "CMakeLists.txt")
    sdkconfig = os.path.join(project_dir, "sdkconfig")
    flasher_args = os.path.join(build, "flasher_args.json")
    app_bin = os.path.join(build, f"{project}.bin")
    for p in (cmakelists, sdkconfig, flasher_args, app_bin):
        if not os.path.isfile(p):
            sys.exit(f"missing build output: {p}")

    version = cmake_value(cmakelists, "PROJECT_VER")
    number = int(cmake_value(cmakelists, "PROJECT_VER_NUMBER"), 0)
    major, minor, patch = (int(n) for n in version.split("."))
    if number != major * 10000 + minor * 100 + patch:
        sys.exit(f"PROJECT_VER {version} and PROJECT_VER_NUMBER {number} do not match — sync them first")
    if app_version(app_bin) != version:
        sys.exit(f"the build is version {app_version(app_bin)}, not {version} — rebuild before packaging")
    config = dict(line.split("=", 1) for line in open(sdkconfig).read().splitlines() if line.startswith("CONFIG_"))
    if config.get("CONFIG_GX_CONTROLS_LIVE") != "y":
        sys.exit("this is a test build whose switches send nothing (CONFIG_GX_CONTROLS_LIVE is off)")
    check_certificate(app_bin, config)

    flash = json.load(open(flasher_args))
    if flash["flash_files"].get(APP_OFFSET) != os.path.basename(app_bin):
        sys.exit(f"the app is not at {APP_OFFSET} — check partitions.csv and the documentation")

    out_dir = os.path.join(repo_root, "releases")
    os.makedirs(out_dir, exist_ok=True)
    merged = os.path.join(out_dir, f"{NAME}-v{version}.bin")
    update = os.path.join(out_dir, f"{NAME}-v{version}-update.bin")

    # flash_args holds offsets and relative paths, meaning esptool must run
    # from the build directory.
    cmd = [sys.executable, "-m", "esptool", "--chip", flash["extra_esptool_args"]["chip"],
           "merge-bin", "-o", merged, "@flash_args"]
    subprocess.run(cmd, check=True, cwd=build)
    shutil.copyfile(app_bin, update)

    for path, offset in ((merged, "0x0"), (update, APP_OFFSET)):
        print(f"Created {os.path.relpath(path, repo_root)} ({os.path.getsize(path) / 1024 / 1024:.1f} MB)  flash at {offset}")


if __name__ == "__main__":
    main()
