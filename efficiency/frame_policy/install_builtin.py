"""Install the frame policy without changing exported kernel structure layouts."""
import argparse
import shutil
from pathlib import Path

HERE = Path(__file__).resolve().parent


def install(kernel, for_kunit=False, device="ace6"):
    version = (kernel / "Makefile").read_text(encoding="utf-8").splitlines()
    sublevel = {"ace6": 118, "opd2413": 89}[device]
    if not {"VERSION = 6", "PATCHLEVEL = 6", f"SUBLEVEL = {sublevel}"}.issubset(version):
        raise SystemExit(f"Frame Policy requires the reviewed {device} 6.6.{sublevel} tree")
    root = kernel / "kernel/sched"
    if not for_kunit and not (root / "ace6_thread_affinity.c").is_file():
        raise SystemExit("Install the reviewed thread affinity and Scene event backend first")
    destination = root / "frame_policy"
    destination.mkdir(exist_ok=True)
    for name in ("Kconfig", "Makefile", "frame_policy.c", "frame_control.h", "frame_policy_uapi.h",
                 "fas_control.h", "fas_tuning_uapi.h", "fas_frames.h", "fas_task_load.h",
                 "frame_policy_kunit.h", "frame_rate.h", "game_constraints.h", "gamehub_fas.h",
                 "scene_policy.h", "scene_policy_uapi.h", "scene_policy_kunit.h",
                 "scene_aux.c", "scene_aux.h", "scene_aux_uapi.h", "scene_aux_policy.h",
                 "scene_aux_plan.h",
                 "scene_limiter_feedback.h", "scene_event_feedback.h",
                 "scene_gpu_aux.c", "scene_gpu_aux.h",
                 "scene_activity_profiles.h"):
        shutil.copyfile(HERE / name, destination / name)
    for name in ("scene_activity_policy.h", "scene_activity_backend.h",
                 "scene_activity_backend.c", "scene_activity_load.h"):
        shutil.copyfile(HERE.parent / "thread_affinity" / name, destination / name)
    shutil.copyfile(HERE / "frame_policy.h", root / "frame_policy.h")
    additions = {
        kernel / "init/Kconfig": 'source "kernel/sched/frame_policy/Kconfig"',
        root / "Makefile": "obj-$(CONFIG_FRAME_POLICY) += frame_policy/",
        kernel / "arch/arm64/configs/gki_defconfig": "CONFIG_FRAME_POLICY=y",
    }
    for path, line in additions.items():
        text = path.read_text(encoding="utf-8")
        if line not in text.splitlines():
            path.write_text(text.rstrip() + "\n" + line + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kernel", required=True, type=Path)
    parser.add_argument("--device", choices=("ace6", "opd2413"), default="ace6")
    parser.add_argument("--for-kunit", action="store_true",
                        help="Install without the Android event provider for isolated kernel tests")
    args = parser.parse_args()
    install(args.kernel, args.for_kunit, args.device)
