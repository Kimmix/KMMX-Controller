"""Embed the firmware checkout's Git revision at build time."""

from pathlib import Path
import subprocess

Import("env")

project_dir = Path(env.subst("$PROJECT_DIR"))
revision = "unknown"
if (project_dir / ".git").exists():
    commit = subprocess.check_output(
        ["git", "rev-parse", "--verify", "HEAD"], cwd=project_dir, text=True
    ).strip()
    changes = subprocess.check_output(
        ["git", "status", "--porcelain=v1", "--untracked-files=normal"],
        cwd=project_dir,
    )
    revision = commit[:12] + ("-dirty" if changes else "")

header = Path(env.subst("$BUILD_DIR")) / "firmware_git.h"
contents = f'#pragma once\n\nconstexpr char FIRMWARE_GIT_COMMIT[] = "{revision}";\n'
header.parent.mkdir(parents=True, exist_ok=True)
if not header.exists() or header.read_text(encoding="ascii") != contents:
    header.write_text(contents, encoding="ascii")
env.Append(CPPPATH=[str(header.parent)])
