#!/usr/bin/env python3
# MashTouch - ESP32-S3 touchscreen brew controller
# Copyright (C) 2026 MashTouch contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Makes a firmware release: sets custom_version in platformio.ini, commits
# "Version X.Y.Z", tags vX.Y.Z with the release notes, pushes both, then
# waits for .github/workflows/release.yml to publish the release and checks
# the manifest the controllers read.
#
#   python tools/release.py [patch|minor|major|X.Y.Z] [notes] [--yes] [--dry-run]
#
#   patch (default)  0.1.1 -> 0.1.2
#   minor / major    0.1.1 -> 0.2.0 / 1.0.0
#   0.3.0-rc1        a pre-release (controllers do not see it)
#   notes            the release notes; "\n" starts a new line. Asked for
#                    when missing.
#
# Runs only on a clean main that matches origin/main. If the push fails,
# the local commit and tag are undone. Standard library only, so it runs
# with PlatformIO's Python (VS Code task "Release: new version").
import json
import os
import re
import subprocess
import sys
import time
import urllib.request

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
INI = os.path.join(ROOT, "platformio.ini")
VERSION_RE = re.compile(r"^(\d+)\.(\d+)\.(\d+)(-[0-9A-Za-z.]+)?$")
WAIT_S = 20 * 60


def fail(msg):
    print("Release stopped: " + msg)
    sys.exit(1)


def git(*args, check=True):
    r = subprocess.run(["git"] + list(args), cwd=ROOT, capture_output=True, text=True)
    if check and r.returncode != 0:
        fail("git %s: %s" % (" ".join(args), (r.stderr or r.stdout).strip()))
    return r.stdout.strip()


def parse(v):
    m = VERSION_RE.match(v)
    if not m:
        fail("'%s' is not a version like 0.2.0 or 0.3.0-rc1" % v)
    # A final release sorts after its pre-releases.
    return (int(m.group(1)), int(m.group(2)), int(m.group(3)), m.group(4) is None)


def current_version():
    with open(INI, encoding="utf-8") as f:
        m = re.search(r"^custom_version\s*=\s*(\S+)\s*$", f.read(), re.M)
    if not m:
        fail("no custom_version in platformio.ini")
    return m.group(1)


def next_version(cur, what):
    major, minor, patch, final = parse(cur)
    if what == "patch":
        return "%d.%d.%d" % (major, minor, patch + (1 if final else 0))
    if what == "minor":
        return "%d.%d.0" % (major, minor + 1)
    if what == "major":
        return "%d.0.0" % (major + 1)
    return what


def set_version(v):
    with open(INI, encoding="utf-8") as f:
        text = f.read()
    text = re.sub(r"^(custom_version\s*=\s*)\S+", lambda m: m.group(1) + v, text, count=1, flags=re.M)
    with open(INI, "w", encoding="utf-8", newline="") as f:
        f.write(text)


def github_repo():
    url = git("remote", "get-url", "origin")
    m = re.search(r"github\.com[:/]([^/]+/[^/]+?)(\.git)?$", url)
    if not m:
        fail("origin is not a GitHub repository: " + url)
    return m.group(1)


def fetch_json(url):
    req = urllib.request.Request(url, headers={"User-Agent": "MashTouch-release-script",
                                               "Accept": "application/vnd.github+json"})
    with urllib.request.urlopen(req, timeout=20) as r:
        return json.loads(r.read().decode("utf-8"))


def wait_for_release(repo, tag, version, prerelease):
    runs_url = "https://api.github.com/repos/%s/actions/runs?event=push&per_page=10" % repo
    print("Waiting for the release build on GitHub (Ctrl+C stops waiting; the build goes on)...")
    run, shown, deadline = None, None, time.time() + WAIT_S
    while time.time() < deadline:
        try:
            runs = fetch_json(runs_url).get("workflow_runs", [])
            run = next((r for r in runs if r.get("head_branch") == tag), None)
        except Exception as e:  # network hiccup or rate limit: try again
            print("  (GitHub did not answer: %s)" % e)
        if run:
            state = run.get("status")
            if state != shown:
                print("  build %s: %s" % (state, run.get("html_url")))
                shown = state
            if state == "completed":
                break
        time.sleep(15)
    else:
        print("Still not finished after %d min. Check: https://github.com/%s/actions" % (WAIT_S // 60, repo))
        return False
    if run.get("conclusion") != "success":
        print("The release build failed (%s): %s" % (run.get("conclusion"), run.get("html_url")))
        print("Fix it, then delete the tag (git push --delete origin %s; git tag -d %s) and release again." % (tag, tag))
        return False
    if prerelease:
        print("Pre-release published: https://github.com/%s/releases/tag/%s" % (repo, tag))
        return True
    try:
        m = fetch_json("https://github.com/%s/releases/latest/download/manifest.json" % repo)
    except Exception as e:
        print("Published, but the manifest could not be read: %s" % e)
        return False
    if m.get("version") != version:
        print("Published, but the latest manifest says %s instead of %s." % (m.get("version"), version))
        return False
    print("Released MashTouch %s: https://github.com/%s/releases/tag/%s" % (version, repo, tag))
    print("Controllers find it at their next daily check (or: update check).")
    return True


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    yes = "--yes" in sys.argv
    dry = "--dry-run" in sys.argv
    what = args[0].strip() if args and args[0].strip() else "patch"
    notes = args[1] if len(args) > 1 else ""

    # Clean main, in step with GitHub.
    if git("branch", "--show-current") != "main":
        fail("not on main")
    if git("status", "--porcelain"):
        fail("uncommitted changes; commit or stash them first")
    git("fetch", "--quiet", "origin", "main", "--tags")
    if git("rev-parse", "HEAD") != git("rev-parse", "origin/main"):
        fail("main differs from origin/main; pull or push first")

    cur = current_version()
    new = next_version(cur, what)
    if parse(new) <= parse(cur):
        fail("%s is not newer than the current version %s" % (new, cur))
    tag = "v" + new
    if git("tag", "-l", tag) or git("ls-remote", "--tags", "origin", "refs/tags/" + tag):
        fail("tag %s exists already" % tag)
    prerelease = "-" in new
    repo = github_repo()

    if not notes.strip():
        try:
            notes = input("Release notes (one line; \\n for a new line): ")
        except EOFError:
            notes = ""
    notes = notes.replace("\\n", "\n").strip() or "Version %s" % new

    print()
    print("  %s -> %s%s" % (cur, new, "  (pre-release)" if prerelease else ""))
    print("  repository  %s" % repo)
    print("  notes:")
    for line in notes.splitlines():
        print("    " + line)
    print()
    if dry:
        print("Dry run: nothing changed.")
        return
    if not yes and input("Commit, tag and push %s? [y/N] " % tag).strip().lower() not in ("y", "yes"):
        print("Nothing changed.")
        return

    set_version(new)
    git("commit", "--quiet", "-am", "Version " + new)
    git("tag", "-a", tag, "-m", "MashTouch %s\n\n%s" % (new, notes))
    push = subprocess.run(["git", "push", "--atomic", "origin", "main", tag], cwd=ROOT, capture_output=True, text=True)
    if push.returncode != 0:
        git("tag", "-d", tag)
        git("reset", "--quiet", "--hard", "HEAD~1")  # the tree was clean before
        fail("push refused, local commit and tag undone:\n" + (push.stderr or push.stdout).strip())
    print("Pushed %s and main." % tag)
    if not wait_for_release(repo, tag, new, prerelease):
        sys.exit(1)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nStopped waiting. The build goes on: see the Actions page on GitHub.")
