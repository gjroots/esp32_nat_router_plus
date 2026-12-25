import os
import shutil
import subprocess
import sys
import zipfile

Import("env")  # type: ignore[name-defined]

config = env.GetProjectConfig()
version = config.get("extra_script_settings", "version")
merge_to_single_bin = int(config.get("extra_script_settings", "merge_to_single_bin"))


def copy_files():
    build_dir = env.subst("$BUILD_DIR")
    os.makedirs("release", exist_ok=True)
    files = [
        (os.path.join(build_dir, "firmware.bin"), f"esp32nat_Router+_v{version}.bin"),
        (os.path.join(build_dir, "bootloader.bin"), "bootloader.bin"),
        (os.path.join(build_dir, "partitions.bin"), "partitions.bin"),
    ]
    for src, dest in files:
        shutil.copyfile(src, os.path.join("release", dest))
    print("==========> Bin files are copied to the /release folder.\n")


def convert_single_bin():
    build_dir = env.subst("$BUILD_DIR")
    binary_path = os.path.join(build_dir, "firmware.bin")
    bootloader_path = os.path.join(build_dir, "bootloader.bin")
    partitions_path = os.path.join(build_dir, "partitions.bin")
    release_path = os.path.join(env.subst("$PROJECT_DIR"), "release")
    merged_file = os.path.join(release_path, f"esp32nat_Router+_full_v{version}_0x0.bin")

    esptool_dir = env.PioPlatform().get_package_dir("tool-esptool")
    if esptool_dir:
        esptool_bin = env.subst("$OBJCOPY") or os.path.join(str(esptool_dir), "esptool")
        cmd = [esptool_bin, "--chip", "esp32", "merge-bin", "-o", merged_file, "--flash-freq", "40m", "--flash-size", "4MB"]
    else:
        esptool_dir = env.PioPlatform().get_package_dir("tool-esptoolpy")
        cmd = [sys.executable, os.path.join(str(esptool_dir), "esptool.py"), "--chip", "esp32", "merge_bin", "-o", merged_file, "--flash_freq", "40m", "--flash_size", "4MB"]

    os.makedirs(release_path, exist_ok=True)
    subprocess.run(
        cmd + ["0x1000", bootloader_path, "0x8000", partitions_path, "0x10000", binary_path],
        check=True,
    )
    zip_all_bins()


def zip_all_bins():
    files = [
        (os.path.join("release", f"esp32nat_Router+_v{version}.bin"), f"esp32nat_Router+_v{version}.bin"),
        (os.path.join("release", "partitions.bin"), "partitions.bin"),
        (os.path.join("release", "bootloader.bin"), "bootloader.bin"),
    ]
    with zipfile.ZipFile(os.path.join("release", f"esp32nat_Router+_v{version}.zip"), "w", zipfile.ZIP_DEFLATED) as zip_obj:
        for src, arcname in files:
            zip_obj.write(src, arcname)

    full_bin = f"esp32nat_Router+_full_v{version}_0x0.bin"
    with zipfile.ZipFile(os.path.join("release", f"esp32nat_Router+_full_v{version}_0x0.zip"), "w", zipfile.ZIP_DEFLATED) as zip_obj:
        zip_obj.write(os.path.join("release", full_bin), full_bin)

    print("\n==========> zip files created successfully")


_packaged = False


def after_build_program(source, target, env):
    global _packaged
    if _packaged:
        return
    build_dir = env.subst("$BUILD_DIR")
    if not all(os.path.exists(os.path.join(build_dir, f)) for f in ("firmware.bin", "bootloader.bin", "partitions.bin")):
        return
    _packaged = True
    print("\n==========> Building Successful\n")
    copy_files()
    if merge_to_single_bin == 1:
        convert_single_bin()


env.AddPostAction("buildprog", after_build_program)
env.AddPreAction("upload", after_build_program)
