import os
import shutil
import subprocess
import sys
import zipfile

Import("env")  # type: ignore[name-defined]

config = env.GetProjectConfig()
version = config.get("extra_script_settings", "version")
merge_to_single_bin = int(config.get("extra_script_settings", "merge_to_single_bin"))


def get_chip_meta():
    mcu = env.BoardConfig().get("build.mcu", "esp32")
    prefix = "esp32nat_Router+" if mcu == "esp32" else f"{mcu}nat_Router+"
    boot_offset = "0x1000" if mcu in ("esp32", "esp32s2") else "0x0"
    flash_size = env.BoardConfig().get("upload.flash_size", "4MB")
    return mcu, prefix, boot_offset, flash_size


def copy_files(prefix):
    build_dir = env.subst("$BUILD_DIR")
    os.makedirs("release", exist_ok=True)
    files = [
        (os.path.join(build_dir, "firmware.bin"), f"{prefix}_v{version}.bin"),
        (os.path.join(build_dir, "bootloader.bin"), f"{prefix}_bootloader.bin"),
        (os.path.join(build_dir, "partitions.bin"), f"{prefix}_partitions.bin"),
    ]
    for src, dest in files:
        shutil.copyfile(src, os.path.join("release", dest))
    print("==========> Bin files are copied to the /release folder.\n")


def convert_single_bin(mcu, prefix, boot_offset, flash_size):
    build_dir = env.subst("$BUILD_DIR")
    binary_path = os.path.join(build_dir, "firmware.bin")
    bootloader_path = os.path.join(build_dir, "bootloader.bin")
    partitions_path = os.path.join(build_dir, "partitions.bin")
    release_path = os.path.join(env.subst("$PROJECT_DIR"), "release")
    merged_file = os.path.join(release_path, f"{prefix}_full_v{version}_0x0.bin")

    esptool_dir = env.PioPlatform().get_package_dir("tool-esptool")
    if esptool_dir:
        esptool_bin = env.subst("$OBJCOPY") or os.path.join(str(esptool_dir), "esptool")
        cmd = [esptool_bin, "--chip", mcu, "merge-bin", "-o", merged_file, "--flash-freq", "40m", "--flash-size", flash_size]
    else:
        esptool_dir = env.PioPlatform().get_package_dir("tool-esptoolpy")
        cmd = [sys.executable, os.path.join(str(esptool_dir), "esptool.py"), "--chip", mcu, "merge_bin", "-o", merged_file, "--flash_freq", "40m", "--flash_size", flash_size]

    os.makedirs(release_path, exist_ok=True)
    subprocess.run(
        cmd + [boot_offset, bootloader_path, "0x8000", partitions_path, "0x10000", binary_path],
        check=True,
    )
    zip_all_bins(prefix)


def zip_all_bins(prefix):
    files = [
        (os.path.join("release", f"{prefix}_v{version}.bin"), f"{prefix}_v{version}.bin"),
        (os.path.join("release", f"{prefix}_partitions.bin"), "partitions.bin"),
        (os.path.join("release", f"{prefix}_bootloader.bin"), "bootloader.bin"),
    ]
    with zipfile.ZipFile(os.path.join("release", f"{prefix}_v{version}.zip"), "w", zipfile.ZIP_DEFLATED) as zip_obj:
        for src, arcname in files:
            zip_obj.write(src, arcname)

    full_bin = f"{prefix}_full_v{version}_0x0.bin"
    with zipfile.ZipFile(os.path.join("release", f"{prefix}_full_v{version}_0x0.zip"), "w", zipfile.ZIP_DEFLATED) as zip_obj:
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
    mcu, prefix, boot_offset, flash_size = get_chip_meta()
    print(f"\n==========> Building Successful ({mcu})\n")
    copy_files(prefix)
    if merge_to_single_bin == 1:
        convert_single_bin(mcu, prefix, boot_offset, flash_size)


env.AddPostAction("buildprog", after_build_program)
env.AddPreAction("upload", after_build_program)
