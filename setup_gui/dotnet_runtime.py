"""Provision a private Microsoft .NET 10 runtime for FFPKG creation."""
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import tarfile
import tempfile
import urllib.request
from urllib.parse import urlparse

METADATA = 'https://builds.dotnet.microsoft.com/dotnet/release-metadata/10.0/releases.json'
HOSTS = {'builds.dotnet.microsoft.com', 'download.visualstudio.microsoft.com', 'dotnetcli.blob.core.windows.net', 'dotnetcli.azureedge.net'}

def official(url):
    parsed = urlparse(url)
    if parsed.scheme != 'https' or parsed.hostname not in HOSTS:
        raise ValueError('Non-Microsoft runtime URL: ' + url)
    return url

def fetch(url):
    response = urllib.request.urlopen(official(url), timeout=60)
    try:
        official(response.geturl())
    except Exception:
        response.close()
        raise
    return response

def compatible(exe):
    if not exe:
        return False
    try:
        result = subprocess.run([str(exe), '--list-runtimes'], capture_output=True, text=True, timeout=15, check=True)
        return any(line.startswith('Microsoft.NETCore.App 10.') for line in result.stdout.splitlines())
    except (OSError, subprocess.SubprocessError):
        return False

def provision_dotnet():
    system = shutil.which('dotnet')
    if compatible(system):
        return system
    if platform.system() != 'Linux' or platform.machine() not in ('x86_64', 'aarch64'):
        raise RuntimeError('FFPKG runtime provisioning requires Linux or WSL on x64/arm64')
    rid = 'linux-' + {'x86_64':'x64', 'aarch64':'arm64'}[platform.machine()]
    cache = Path(os.environ.get('XDG_CACHE_HOME', str(Path.home()/'.cache'))) / 'freedink-ps5/dotnet10' / rid
    cache.mkdir(parents=True, exist_ok=True)
    for entry in sorted(cache.glob('10.*'), reverse=True):
        if compatible(entry/'dotnet'):
            return str(entry/'dotnet')
    with fetch(METADATA) as response:
        metadata = json.load(response)
    version = metadata['latest-runtime']
    if not version.startswith('10.') or not all(p.isdigit() for p in version.split('.')):
        raise ValueError('Invalid Microsoft runtime version')
    release = next(r['runtime'] for r in metadata['releases'] if r.get('runtime',{}).get('version') == version)
    file = next(f for f in release['files'] if f['rid'] == rid and f['name'] == 'dotnet-runtime-' + rid + '.tar.gz')
    print('Downloading Microsoft .NET runtime ' + version, flush=True)
    with tempfile.TemporaryDirectory(prefix='.runtime-', dir=cache) as tmp:
        tmp = Path(tmp)
        archive = tmp/'runtime.tar.gz'
        with fetch(file['url']) as response, archive.open('wb') as out:
            shutil.copyfileobj(response, out)
        with archive.open('rb') as src:
            if hashlib.file_digest(src,'sha512').hexdigest().lower() != file['hash'].lower():
                raise ValueError('Microsoft runtime SHA-512 mismatch')
        stage = tmp/'runtime'
        stage.mkdir()
        with tarfile.open(archive) as tar:
            tar.extractall(stage, filter='data')
        if not compatible(stage/'dotnet'):
            raise RuntimeError('Downloaded .NET runtime failed validation')
        target = cache/version
        try:
            stage.rename(target)
        except OSError:
            if not compatible(target/'dotnet'):
                raise
        return str(target/'dotnet')
