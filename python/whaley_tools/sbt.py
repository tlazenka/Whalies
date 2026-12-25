"""Launch the pinned sbt distribution with its verified checksum."""
import hashlib
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import urllib.request

VERSION = "1.12.4"
SHA256 = "45eb459f46b234ccdfe4a16c6863dc5a793ac5f71acc2412a2b2b5b176461104"


def output(*command: str) -> str:
    result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    return result.stdout.strip() if result.returncode == 0 else ""


def from_homebrew(environment) -> dict[str, str]:
    """On a Mac, where Homebrew keeps the Java, LLVM and libraries that Scala Native needs. What is set already stays."""
    homebrew = output("brew", "--prefix") if sys.platform == "darwin" and shutil.which("brew") else ""
    if not homebrew:
        return {}
    found = {}
    java = Path(output("brew", "--prefix", "openjdk@17"), "libexec/openjdk.jdk/Contents/Home")
    if "JAVA_HOME" not in environment and java.is_dir():
        found["JAVA_HOME"] = str(java)
    llvm = Path(output("brew", "--prefix", "llvm"), "bin")
    if (llvm / "clang").is_file():
        found["PATH"] = os.pathsep.join([str(llvm), environment.get("PATH", "")])
    if "SDKROOT" not in environment:
        found["SDKROOT"] = output("xcrun", "--sdk", "macosx", "--show-sdk-path")
    if "WHALEY_NATIVE_LIB" not in environment:
        found["WHALEY_NATIVE_LIB"] = str(Path(homebrew, "lib"))
    return {name: value for name, value in found.items() if value}


def launch(root: Path, arguments: list[str]) -> int:
    scala = root / "Scala"
    jar = scala / "target" / "tools" / f"sbt-launch-{VERSION}.jar"
    jar.parent.mkdir(parents=True, exist_ok=True)
    if not jar.is_file():
        url = f"https://repo.maven.apache.org/maven2/org/scala-sbt/sbt-launch/{VERSION}/sbt-launch-{VERSION}.jar"
        with urllib.request.urlopen(url, timeout=60) as response:
            content = response.read()
        if hashlib.sha256(content).hexdigest() != SHA256:
            raise RuntimeError("Downloaded sbt launcher checksum does not match")
        jar.write_bytes(content)
    if hashlib.sha256(jar.read_bytes()).hexdigest() != SHA256:
        raise RuntimeError("Cached sbt launcher checksum does not match")
    environment = {**os.environ, **from_homebrew(os.environ)}
    java = str(Path(environment["JAVA_HOME"]) / "bin" / "java") if "JAVA_HOME" in environment else "java"
    options = shlex.split(os.environ.get("WHALEY_JAVA_OPTS", "-Xmx2G -XX:ActiveProcessorCount=4"))
    return subprocess.call([
        java, *options, "-Dsbt.supershell=false", "-Dsbt.server.autostart=false",
        "-jar", str(jar), *arguments,
    ], cwd=scala, env=environment)


def run(args, root: Path) -> int:
    arguments = args.arguments
    if arguments[:1] == ["--"]:
        arguments = arguments[1:]
    return launch(root, arguments)
