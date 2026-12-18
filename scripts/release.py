"""Prepare and publish ResonatorNext from the repository root via mise."""

import argparse
import fcntl
import re
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile

CMAKE = Path("CMakeLists.txt")
BUILD = Path("build")
PACKAGES = Path("build/release")
DRAFT = "<!-- DRAFT -->"
VERSION = r"(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)"
PROJECT = re.compile(rf"^project\(ResonatorNext VERSION ({VERSION}) ", re.MULTILINE)


def run(*args, **kwargs):
    subprocess.run(args, check=True, **kwargs)


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def number(version):
    if not re.fullmatch(VERSION, version):
        sys.exit(f"Expected X.Y.Z, got {version!r}")
    return tuple(map(int, version.split(".")))


def previous_release(tag):
    tags = output("gh", "api", "--paginate", "repos/{owner}/{repo}/releases",
                  "--jq", ".[] | [.tag_name, .draft] | @tsv")
    published = []
    for line in tags.splitlines():
        name, draft = line.split("\t")
        if name == tag:
            sys.exit(f"{tag} already exists on GitHub. Check published and draft releases.")
        if draft == "false" and re.fullmatch("v" + VERSION, name):
            published.append(name)
    if not tags:
        return None
    if not published:
        sys.exit("No published vX.Y.Z release found. Check existing releases and drafts.")
    previous = max(published, key=lambda name: number(name[1:]))
    if number(tag[1:]) <= number(previous[1:]):
        sys.exit(f"{tag} must be newer than {previous}.")
    return previous


def prepare_notes(notes, tag, previous):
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
        file.write(f"# Resonator Next {tag}\n\n{DRAFT}\n{changes}\n")


def build_plugins():
    run("cmake", "-S", ".", "-B", BUILD, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_OSX_ARCHITECTURES=arm64", "-DRESONATOR_BUILD_TESTS=ON")
    run("cmake", "--build", BUILD, "--parallel")


def check_sources():
    repo = Path("references/aquanode-plugins")
    with TemporaryDirectory() as directory:
        git = ("env", f"GIT_INDEX_FILE={directory}/index", "git", "-C", repo)
        run(*git, "read-tree", "35f0676f1d1ba2ac6841abc7a65bab8587a11ab0")
        run(*git, "apply", "--cached", Path("resonate.patch").resolve())
        src = "effects/resonate/src"
        run(*git, "diff", "--exit-code", "--", src)
        if output(*git, "ls-files", "--others", "--", src):
            sys.exit(f"Unexpected files in {repo / src}. Check resonate.patch.")


def build_package(tag):
    check_sources()
    build_plugins()
    run("ctest", "--test-dir", BUILD, "--no-tests=error", "--output-on-failure")

    artifacts = BUILD / "ResonatorNext_artefacts/Release"
    bundles = [artifacts / "CLAP/Resonator Next.clap", artifacts / "VST3/Resonator Next.vst3"]
    PACKAGES.mkdir(parents=True, exist_ok=True)
    archive = PACKAGES / f"ResonatorNext-{tag}-macOS-arm64.zip"
    with TemporaryDirectory() as directory:
        temporary = Path(directory).resolve() / archive.name
        for bundle in bundles:
            copy = temporary.parent / bundle.name
            run("ditto", bundle, copy)
            run("codesign", "--force", "--sign", "-", copy)
            run("codesign", "--verify", "--strict", copy)
            run("lipo", copy / "Contents/MacOS/Resonator Next", "-verify_arch", "arm64")
            run("zip", "-qry", temporary, copy.name, cwd=copy.parent)
        with ZipFile(temporary) as package:
            roots = {p.split("/")[0] for p in package.namelist()}
            if package.testzip() or roots != {bundle.name for bundle in bundles}:
                sys.exit("Invalid ZIP contents.")
        temporary.replace(archive)
    print(f"Verified {archive} (Resonator Next.clap, Resonator Next.vst3)")
    return archive


def check_clean():
    if output("git", "status", "--porcelain"):
        sys.exit("Commit the reviewed changes before publishing.")


def publish(notes, tag, commit):
    heading, _, body = notes.read_text(encoding="utf-8").partition("\n")
    title = heading.removeprefix("# ").strip()
    if not heading.startswith("# ") or not title or not body.strip() or DRAFT in heading + body:
        sys.exit(f"Finish the title and Description in {notes} before publishing.")
    run("git", "ls-files", "--error-unmatch", notes)
    ref = f"refs/tags/{tag}"
    local = output("git", "tag", "--list", tag)
    if local and output("git", "rev-parse", f"{ref}^{{commit}}") != commit:
        sys.exit(f"Local {tag} points to another commit.")
    repo = "repos/{owner}/{repo}"
    remote = output("gh", "api", f"{repo}/git/matching-refs/tags/{tag}",
                    "--jq", f'.[] | select(.ref == "{ref}") | .object.sha')
    if remote and remote != commit:
        sys.exit(f"GitHub tag {tag} does not point directly to {commit}.")
    main = output("gh", "api", f"{repo}/commits/main", "--jq", ".sha")
    if main != commit:
        branch = output("git", "branch", "--show-current")
        if branch == "main" and output("git", "merge-base", main, commit) == main:
            sys.exit("未公開です。手元で git push origin main を実行後、mise run release を再実行してください。")
        sys.exit("GitHub の main と公開対象が異なります。履歴を確認してください。")
    archive = build_package(tag)
    check_clean()
    if output("git", "rev-parse", "HEAD") != commit:
        sys.exit("HEAD changed during the build.")
    run("gh", "release", "create", tag, archive, "--target", commit, "--title", title,
        "--notes-file", "-", input=body.strip() + "\n", text=True)


def main():
    parser = argparse.ArgumentParser()
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("build")
    commands.add_parser("prepare").add_argument("version")
    commands.add_parser("publish")
    args = parser.parse_args()

    if args.command == "build":
        build_plugins()
        return

    if args.command == "publish":
        check_clean()
        commit = output("git", "rev-parse", "HEAD")
    source = CMAKE.read_text(encoding="utf-8")
    project = PROJECT.search(source)
    if not project:
        sys.exit("Cannot read ResonatorNext VERSION from CMakeLists.txt.")
    current = project.group(1)
    version = args.version if args.command == "prepare" else current
    if number(version) < number(current):
        sys.exit(f"Cannot downgrade from {current} to {version}.")
    tag = f"v{version}"
    notes = Path(f"release-notes/{tag}.md")
    if "origin" in output("git", "remote").splitlines():
        previous = previous_release(tag)
    elif args.command == "prepare" and not output("git", "tag", "--list", "v*"):
        print("No origin or local version tags. Preparing an initial release from all commits.")
        previous = None
    else:
        sys.exit("Configure origin to check GitHub releases before continuing.")
    if args.command == "prepare":
        prepare_notes(notes, tag, previous)
        if current != version:
            CMAKE.write_text(source[:project.start(1)] + version + source[project.end(1):], encoding="utf-8")
        build_package(tag)
        print(f"Review {notes} and the build results before publishing.")
    else:
        publish(notes, tag, commit)


if __name__ == "__main__":
    try:
        BUILD.mkdir(parents=True, exist_ok=True)
        with (BUILD / "release.lock").open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            main()
    except BlockingIOError:
        sys.exit("Another ResonatorNext build or release task is running.")
    except (OSError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
