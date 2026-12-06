#!/usr/bin/env python3
"""Make signed releases for the NuMC3DS in-game updater.

  make_update.py keygen  --key PATH
      Creates the P-384 signing key (once). Keep PATH offline and backed up, never in a repository. Prints the
      public key for UPDATE_PUBLIC_KEY in update.local.mk.

  make_update.py pubkey  --key PATH
      Prints the public key of an existing signing key.

  make_update.py release --key PATH --tag TAG --build N --notes FILE [--base-build N] [--state DIR] [--input DIR]
      Signs build/out/00040000001B8700 as build N. Writes DIR/TAG/: update-v1.manifest plus one <sha256>.bin per file
      that no earlier release published. Upload everything in DIR/TAG as the assets of GitHub release TAG and mark it
      as the latest release. DIR (default build/releases) keeps state.json, which records what earlier releases
      published, so unchanged files point at the release that already has them and removed files get deleted.

The private key is used only through the openssl command line, so it never leaves the key file. Signing needs
openssl (Git for Windows and MSYS2 both have it).
"""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TITLE_ID = "00040000001B8700"
FORMAT = "NUMC3DS_UPDATE_1"
REVISION = "9408"
MANIFEST = "update-v1.manifest"

# limits checked by core/update/update_manifest.cpp
MANIFEST_LIMIT = 96 * 1024
ENTRY_LIMIT = 384
NOTES_LIMIT = 4096
FILE_LIMIT = 128 * 1024 * 1024
SIGNATURE_BYTES = 96
REQUIRED = ("code.ips", "romfs/numc3ds/native.bin")
PATH_CHARS = set("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_./")
TAG_CHARS = set("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_.")
# DER SubjectPublicKeyInfo header of a P-384 key (id-ecPublicKey, secp384r1), followed by the 97-byte point
SPKI_PREFIX = bytes.fromhex("3076301006072a8648ce3d020106052b81040022036200")


def fail(message):
    sys.exit("error: " + message)


def openssl():
    found = shutil.which("openssl")
    for candidate in (found, r"C:\Program Files\Git\usr\bin\openssl.exe", r"C:\Program Files\Git\mingw64\bin\openssl.exe",
                      r"C:\msys64\ucrt64\bin\openssl.exe", r"C:\msys64\usr\bin\openssl.exe"):
        if candidate and Path(candidate).is_file():
            return candidate
    fail("openssl not found (install Git for Windows or put openssl on PATH)")


def run(*args, data=None):
    result = subprocess.run([openssl(), *args], input=data, capture_output=True)
    if result.returncode:
        fail("openssl " + args[0] + " failed: " + result.stderr.decode(errors="replace").strip())
    return result.stdout


def inside_git_repository(path):
    for parent in [path, *path.parents]:
        if (parent / ".git").exists():
            return parent
    return None


def public_key(key):
    der = run("pkey", "-in", str(key), "-pubout", "-outform", "DER")
    if len(der) != len(SPKI_PREFIX) + 97 or not der.startswith(SPKI_PREFIX):
        fail(str(key) + " is not a P-384 key")
    return der[len(SPKI_PREFIX):]


def show_public_key(point):
    print("Public key (put this in update.local.mk):")
    print()
    print("UPDATE_RELEASE_ROOT := https://github.com/<owner>/<repository>/releases/")
    print("UPDATE_PUBLIC_KEY   := " + point.hex())


def keygen(args):
    key = Path(args.key).resolve()
    if key.exists():
        fail(str(key) + " already exists; refusing to overwrite a signing key")
    repository = inside_git_repository(key.parent)
    if repository:
        fail(str(key) + " is inside the git repository " + str(repository) + "; keep the signing key outside")
    key.parent.mkdir(parents=True, exist_ok=True)
    pem = run("genpkey", "-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-384", "-pkeyopt",
              "ec_param_enc:named_curve")
    descriptor = os.open(key, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(descriptor, "wb") as output:
        output.write(pem)
    print("Wrote the signing key to " + str(key))
    print("Back it up offline. Anyone with this file can push code to every player using your channel.")
    print()
    show_public_key(public_key(key))


def der_integer(data, at):
    if data[at] != 0x02:
        fail("unexpected openssl signature encoding")
    length = data[at + 1]
    if length & 0x80:
        fail("unexpected openssl signature encoding")
    value = int.from_bytes(data[at + 2:at + 2 + length], "big")
    return value, at + 2 + length


def raw_signature(der):
    """openssl writes ECDSA-Sig-Value (DER); the client's BearSSL verifier takes r || s, 48 bytes each"""
    if der[0] != 0x30:
        fail("unexpected openssl signature encoding")
    at = 3 if der[1] & 0x80 else 2
    r, at = der_integer(der, at)
    s, at = der_integer(der, at)
    if at != len(der):
        fail("unexpected openssl signature encoding")
    return r.to_bytes(48, "big") + s.to_bytes(48, "big")


def der_signature(raw):
    def integer(value):
        body = value.to_bytes(48, "big").lstrip(b"\0") or b"\0"
        if body[0] & 0x80:
            body = b"\0" + body
        return bytes((0x02, len(body))) + body
    body = integer(int.from_bytes(raw[:48], "big")) + integer(int.from_bytes(raw[48:], "big"))
    return bytes((0x30, len(body))) + body


def sign(key, content):
    with tempfile.TemporaryDirectory() as work:
        message = Path(work) / "manifest"
        message.write_bytes(content)
        signature = raw_signature(run("dgst", "-sha384", "-sign", str(key), str(message)))
        # check it the way the client will: the public key alone, over the same bytes
        point = public_key(key)
        public = Path(work) / "public.der"
        public.write_bytes(SPKI_PREFIX + point)
        encoded = Path(work) / "signature.der"
        encoded.write_bytes(der_signature(signature))
        run("dgst", "-sha384", "-verify", str(public), "-keyform", "DER", "-signature", str(encoded), str(message))
    return signature


def check_path(path):
    allowed = path in ("code.ips", "NUMC3DS-CHANGELOG.txt") or path.startswith(("romfs/", "language-files/"))
    parts = path.split("/")
    if (not allowed or len(path) >= 200 or not set(path) <= PATH_CHARS or any(part in ("", ".", "..") for part in parts)
            or any(part.endswith(".") for part in parts)):
        fail("the updater does not accept the path " + path)


def check_tag(tag):
    if not tag or len(tag) > 64 or tag[0] == "." or not set(tag) <= TAG_CHARS:
        fail("tags may only use letters, digits, - _ . (at most 64, not starting with .)")


def check_notes(notes):
    try:
        text = notes.decode("utf-8")
    except UnicodeDecodeError:
        fail("the notes must be UTF-8")
    if not notes or len(notes) > NOTES_LIMIT:
        fail("the notes must be 1 to %d bytes (UTF-8)" % NOTES_LIMIT)
    for character in text:
        if (ord(character) < 32 and character != "\n") or character == "\u00a7":
            fail("the notes may not contain control characters (except newlines) or the section sign")


def scan(folder, changelog):
    files = {}
    for path in sorted(folder.rglob("*")):
        if path.is_file():
            files[path.relative_to(folder).as_posix()] = path
    if changelog:
        files["NUMC3DS-CHANGELOG.txt"] = Path(changelog)
    for required in REQUIRED:
        if required not in files:
            fail(str(folder) + " has no " + required + "; build first")
    result = {}
    for relative, path in files.items():
        check_path(relative)
        data = path.read_bytes()
        if not data:
            fail(relative + " is empty; GitHub cannot host empty release assets")
        if len(data) > FILE_LIMIT:
            fail(relative + " is larger than the updater accepts")
        result[relative] = {"path": path, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}
    return result


def compiled_build(folder):
    """BUILD_NUMBER of the last build, when releasing the default build output"""
    header = ROOT / "build" / "gen" / "numc3ds_build.h"
    if folder != (ROOT / "build" / "out" / TITLE_ID).resolve() or not header.is_file():
        return None
    for line in header.read_text("utf-8").splitlines():
        if line.startswith("#define NUMC3DS_BUILD_NUMBER "):
            return int(line.split()[2])
    return None


def load_state(path):
    if not path.exists():
        return {"build": 0, "tags": [], "published": {}, "files": {}, "removed": {}}
    return json.loads(path.read_text("utf-8"))


def release(args):
    key = Path(args.key).resolve()
    if not key.is_file():
        fail(str(key) + " does not exist (run keygen first)")
    tag = args.tag
    check_tag(tag)
    state_folder = Path(args.state).resolve()
    state_path = state_folder / "state.json"
    state = load_state(state_path)
    if tag in state["tags"]:
        fail("tag " + tag + " was already released")
    if args.build <= state["build"]:
        fail("build %d is not newer than the last release (%d); players only take higher builds"
             % (args.build, state["build"]))
    built = compiled_build(Path(args.input).resolve())
    if built is not None and built != args.build:
        fail("the build in %s was compiled as build %d, not %d; players would be offered it again after installing"
             % (args.input, built, args.build))
    notes = Path(args.notes).read_bytes().replace(b"\r\n", b"\n").rstrip(b"\n")
    check_notes(notes)

    files = scan(Path(args.input).resolve(), args.changelog)
    published = dict(state["published"])  # sha256 -> tag of the release that has <sha256>.bin
    removed = {path: entry for path, entry in state["removed"].items() if path not in files}
    for path, entry in state["files"].items():
        if path not in files:
            removed[path] = entry
    upload = {}
    lines = []
    for path, file in files.items():
        if file["sha256"] not in published:
            published[file["sha256"]] = tag
            upload[file["sha256"]] = file["path"]
        lines.append("+\t%d\t%s\t%s\t%s\n" % (file["size"], file["sha256"], published[file["sha256"]], path))
    for path, entry in sorted(removed.items()):
        lines.append("-\t%d\t%s\t\t%s\n" % (entry["size"], entry["sha256"], path))
    if len(lines) > ENTRY_LIMIT:
        fail("%d entries; the updater accepts at most %d" % (len(lines), ENTRY_LIMIT))

    header = "%s\n%s\n%s\n%d\n%d\n%d\n%d\n" % (FORMAT, TITLE_ID, REVISION, args.base_build, args.build, len(lines),
                                             len(notes))
    content = header.encode() + notes + "".join(lines).encode()
    if len(content) + SIGNATURE_BYTES > MANIFEST_LIMIT:
        fail("the manifest is larger than the updater accepts")
    manifest = content + sign(key, content)

    output = state_folder / tag
    if output.exists():
        fail(str(output) + " already exists")
    output.mkdir(parents=True)
    (output / MANIFEST).write_bytes(manifest)
    for sha256, path in upload.items():
        shutil.copyfile(path, output / (sha256 + ".bin"))

    state = {
        "build": args.build,
        "tags": state["tags"] + [tag],
        "published": published,
        "files": {path: {"size": file["size"], "sha256": file["sha256"]} for path, file in files.items()},
        "removed": removed,
    }
    temporary = state_path.with_suffix(".tmp")
    temporary.write_text(json.dumps(state, indent=1, sort_keys=True) + "\n", "utf-8")
    temporary.replace(state_path)

    print("Release %s (build %d): %d files, %d new, %d removed" % (tag, args.build, len(files), len(upload),
                                                                  len(removed)))
    print()
    print("1. On GitHub, create release " + tag + " (Releases > Draft a new release, new tag " + tag + ").")
    print("2. Attach every file in " + str(output) + " (%d files)." % (len(upload) + 1))
    print("3. Publish it as the latest release (not a pre-release).")
    print()
    print("Keep " + str(state_path) + ": the next release needs it.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    for name in ("keygen", "pubkey"):
        command = commands.add_parser(name)
        command.add_argument("--key", required=True, help="signing key file (PEM)")
    command = commands.add_parser("release")
    command.add_argument("--key", required=True, help="signing key file (PEM)")
    command.add_argument("--tag", required=True, help="GitHub release tag, e.g. v2317")
    command.add_argument("--build", required=True, type=int, help="build number; must match BUILD_NUMBER")
    command.add_argument("--notes", required=True, help="UTF-8 text file with the patch notes shown in game")
    command.add_argument("--base-build", type=int, default=0, help="only offer to this build (default: any)")
    command.add_argument("--changelog", help="file to install as NUMC3DS-CHANGELOG.txt")
    command.add_argument("--input", default=str(ROOT / "build" / "out" / TITLE_ID), help="build output folder")
    command.add_argument("--state", default=str(ROOT / "build" / "releases"), help="release history folder")
    args = parser.parse_args()
    if args.command == "keygen":
        keygen(args)
    elif args.command == "pubkey":
        show_public_key(public_key(Path(args.key).resolve()))
    else:
        release(args)


if __name__ == "__main__":
    main()
