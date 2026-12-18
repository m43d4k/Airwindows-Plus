"""Prepare and publish Airwindows Plus from the repository root via mise."""

import argparse
import fcntl
import plistlib
import re
import subprocess
import sys
from pathlib import Path
from zipfile import ZipFile

BUILD = Path("build")
PACKAGES = Path("build/release")
DRAFT = "<!-- DRAFT -->"
VERSION = r"(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)"


def run(*args, **kwargs):
    subprocess.run(args, check=True, **kwargs)


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def number(version):
    if not re.fullmatch(VERSION, version):
        sys.exit(f"Expected X.Y.Z, got {version!r}")
    return tuple(map(int, version.split(".")))


def previous_release(prefix, tag):
    tags = output("gh", "api", "--paginate", "repos/{owner}/{repo}/releases",
                  "--jq", ".[] | [.tag_name, .draft] | @tsv")
    published = []
    for line in tags.splitlines():
        name, draft = line.split("\t")
        if not name.startswith(prefix):
            continue
        if name == tag:
            sys.exit(f"{tag} already exists on GitHub. Check published and draft releases.")
        if draft == "false" and re.fullmatch(VERSION, name[len(prefix):]):
            published.append(name)
    if not published:
        return None
    previous = max(published, key=lambda name: number(name[len(prefix):]))
    if number(tag[len(prefix):]) <= number(previous[len(prefix):]):
        sys.exit(f"{tag} must be newer than {previous}.")
    return previous


def prepare_notes(notes, device, version, previous):
    if notes.is_file():
        print(f"Keeping existing {notes}")
        return
    revisions = "HEAD"
    if previous:
        base = output("gh", "api", f"repos/{{owner}}/{{repo}}/commits/{previous}", "--jq", ".sha")
        run("git", "merge-base", "--is-ancestor", base, "HEAD")
        revisions = f"{base}..HEAD"
    changes = output("git", "log", "--format=- %s", revisions)
    notes.parent.mkdir(exist_ok=True)
    with notes.open("x", encoding="utf-8") as file:
        file.write(f"# {device}+ v{version}\n\n{DRAFT}\n{changes}\n")


def build_plugins(device=None):
    run("cmake", "-S", ".", "-B", BUILD, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_OSX_ARCHITECTURES=arm64", "-DBUILD_TESTING=ON")
    targets = ["--target", f"{device}_CLAP", f"{device}_VST3", f"{device}_tests"] if device else []
    run("cmake", "--build", BUILD, *targets)


def build_package(device, version):
    build_plugins(device)
    run("ctest", "--test-dir", BUILD, "-R", rf"^{device}\.", "--no-tests=error", "--output-on-failure")

    bundles = [BUILD / device / f"{device}+.{ext}" for ext in ("clap", "vst3")]
    PACKAGES.mkdir(parents=True, exist_ok=True)
    archive = PACKAGES / f"{device}Plus-v{version}-macOS-arm64.zip"
    temporary = archive.with_suffix(".tmp.zip")
    temporary.unlink(missing_ok=True)
    for bundle in bundles:
        run("codesign", "--verify", "--strict", bundle)
        contents = bundle / "Contents"
        with (contents / "Info.plist").open("rb") as file:
            if plistlib.load(file)["CFBundleShortVersionString"] != version:
                sys.exit(f"Unexpected version in {bundle}")
        if output("lipo", "-archs", contents / "MacOS" / f"{device}+") != "arm64":
            sys.exit(f"Expected arm64 only in {bundle}")
        if (contents / "Resources/Airwindows-LICENSE.txt").read_bytes() != Path("Airwindows-LICENSE.txt").read_bytes():
            sys.exit(f"Incorrect license in {bundle}")
        run("zip", "-qry", temporary.resolve(), bundle.name, cwd=bundle.parent)
    with ZipFile(temporary) as package:
        roots = {p.split("/")[0] for p in package.namelist()}
        if package.testzip() or roots != {bundle.name for bundle in bundles}:
            sys.exit("Invalid ZIP contents.")
    temporary.replace(archive)
    print(f"Verified {archive} ({device}+.clap, {device}+.vst3)")
    return archive


def check_clean():
    if output("git", "status", "--porcelain"):
        sys.exit("Commit the reviewed changes before publishing.")


def publish(device, version, notes, tag, commit):
    heading, _, body = notes.read_text(encoding="utf-8").partition("\n")
    title = heading.removeprefix("# ").strip()
    if not heading.startswith("# ") or not title or not body.strip() or DRAFT in heading + body:
        sys.exit(f"Finish the title and Description in {notes} before publishing.")
    run("git", "ls-files", "--error-unmatch", notes)
    ref = f"refs/tags/{tag}"
    local = output("git", "tag", "--list", tag)
    if local and output("git", "rev-parse", f"{ref}^{{commit}}") != commit:
        sys.exit(f"Local {tag} points to another commit.")
    try:
        run("gh", "api", f"repos/{{owner}}/{{repo}}/git/commits/{commit}", "--silent")
    except subprocess.CalledProcessError:
        sys.exit(f"Cannot verify HEAD {commit} on GitHub. Check repository access and ensure the commit is on GitHub.")
    archive = build_package(device, version)
    check_clean()
    if output("git", "rev-parse", "HEAD") != commit:
        sys.exit("HEAD changed during the build.")
    remote = output("gh", "api", f"repos/{{owner}}/{{repo}}/git/matching-refs/tags/{tag}",
                    "--jq", f'.[] | select(.ref == "{ref}") | .object.sha')
    if remote and remote != commit:
        sys.exit(f"GitHub tag {tag} does not point directly to HEAD.")
    if not remote:
        run("gh", "api", "--method", "POST", "repos/{owner}/{repo}/git/refs",
            "-f", f"ref={ref}", "-f", f"sha={commit}", "--silent")
    if not local:
        run("git", "tag", tag, commit)
    run("gh", "release", "create", tag, archive, "--verify-tag", "--title", title,
        "--notes-file", "-", input=body.strip() + "\n", text=True)


def main():
    parser = argparse.ArgumentParser()
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("build")
    prepare = commands.add_parser("prepare")
    prepare.add_argument("device")
    prepare.add_argument("version")
    commands.add_parser("publish").add_argument("device")
    args = parser.parse_args()

    if args.command == "build":
        build_plugins()
        return

    if args.command == "publish":
        check_clean()
        commit = output("git", "rev-parse", "HEAD")
    device = args.device
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*", device):
        sys.exit("Invalid device name.")
    cmake = Path("plugins") / device / "CMakeLists.txt"
    source = cmake.read_text(encoding="utf-8")
    project = re.search(rf"^warf_plugin\({device}\s+\w+\s+({VERSION})(?=[\s)])", source, re.MULTILINE)
    if not project:
        sys.exit(f"Cannot read {device} version from {cmake}.")
    current = project.group(1)
    version = args.version if args.command == "prepare" else current
    if number(version) < number(current):
        sys.exit(f"Cannot downgrade from {current} to {version}.")
    prefix = f"{device.lower()}-v"
    tag = prefix + version
    notes = Path(f"release-notes/{tag}.md")
    previous = previous_release(prefix, tag)
    if args.command == "prepare":
        prepare_notes(notes, device, version, previous)
        if current != version:
            cmake.write_text(source[:project.start(1)] + version + source[project.end(1):], encoding="utf-8")
        build_package(device, version)
        print(f"Review {notes} and the build results before publishing.")
    else:
        publish(device, version, notes, tag, commit)


if __name__ == "__main__":
    try:
        BUILD.mkdir(parents=True, exist_ok=True)
        with (BUILD / "release.lock").open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            main()
    except BlockingIOError:
        sys.exit("Another Airwindows Plus build or release task is running.")
    except (OSError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
