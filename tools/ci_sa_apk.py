#!/usr/bin/env python3
"""APK del juego en Linux (GitHub Actions): lo mismo que tools/build_sa_apk.py, sin las rutas de Windows.

Uso:
    python3 tools/ci_sa_apk.py --sdk $ANDROID_HOME --ndk <ndk> --build .build/sa-android --salida dist/x.apk \
        [--paquete org.resa.evolved.opt --nombre "reSA 60"] [--keystore debug.keystore]

Las bibliotecas salen de native/sa (cmake --build ... --target resa_sa): libmain.so y libSDL2.so; libc++_shared.so del
NDK. Con --paquete el APK se instala junto al original (mismos datos en /sdcard/reSA, ajustes propios).
"""
import argparse
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
JAVA = ROOT / 'android_sa'
JAVA_SDL = ROOT / 'upstream/SDL2/android-project/app/src/main/java'
MIN_API = '26'


def run(*args):
    print('+', ' '.join(str(a) for a in args), flush=True)
    subprocess.run([str(a) for a in args], check=True)


def ultimo(carpeta: Path, patron: str) -> Path:
    candidatos = sorted(carpeta.glob(patron))
    if not candidatos:
        sys.exit(f'falta {patron} en {carpeta}')
    return candidatos[-1]


def buscar_so(build: Path, nombre: str) -> Path:
    candidatos = sorted(build.rglob(nombre), key=lambda p: p.stat().st_mtime, reverse=True)
    if not candidatos:
        sys.exit(f'falta {nombre} en {build}: compila antes el destino resa_sa')
    return candidatos[0]


def manifiesto(destino: Path, paquete: str | None, nombre: str | None, version: str | None) -> Path:
    texto = (JAVA / 'AndroidManifest.xml').read_text(encoding='utf-8')
    original = re.search(r'package="([^"]+)"', texto).group(1)
    # las actividades con su nombre completo: el codigo Java sigue en el paquete original
    texto = re.sub(r'android:name="\.', f'android:name="{original}.', texto)
    if paquete:
        texto = texto.replace(f'package="{original}"', f'package="{paquete}"', 1)
    if nombre:
        texto = re.sub(r'android:label="[^"]*"', f'android:label="{nombre}"', texto, count=1)
    if version:
        texto = re.sub(r'android:versionName="[^"]*"', f'android:versionName="{version}"', texto, count=1)
    destino.write_text(texto, encoding='utf-8')
    return destino


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--sdk', type=Path, required=True)
    p.add_argument('--ndk', type=Path, required=True)
    p.add_argument('--build', type=Path, default=ROOT / '.build/sa-android')
    p.add_argument('--salida', type=Path, required=True)
    p.add_argument('--paquete')
    p.add_argument('--nombre')
    p.add_argument('--version')
    p.add_argument('--keystore', type=Path, default=ROOT / '.build/android/debug.keystore')
    a = p.parse_args()

    bt = ultimo(a.sdk / 'build-tools', '3[6-9]*')
    android_jar = ultimo(a.sdk / 'platforms', 'android-3[6-9]') / 'android.jar'
    llvm = a.ndk / 'toolchains/llvm/prebuilt/linux-x86_64'
    work = ROOT / '.build/android-sa'
    if work.exists():
        shutil.rmtree(work)
    (work / 'lib').mkdir(parents=True)

    # las bibliotecas sin informacion de depuracion (los simbolos se quedan, para los informes de fallos)
    libs = []
    for nombre, origen in (('libmain.so', buscar_so(a.build, 'libmain.so')),
                           ('libSDL2.so', buscar_so(a.build, 'libSDL2.so')),
                           ('libc++_shared.so', llvm / 'sysroot/usr/lib/aarch64-linux-android/libc++_shared.so')):
        destino = work / 'lib' / nombre
        run(llvm / 'bin/llvm-strip', '--strip-debug', '-o', destino, origen)
        libs.append((f'lib/arm64-v8a/{nombre}', destino))
        print(f'  {nombre}: {destino.stat().st_size // 1024} KB')

    # Java: el juego y SDL2
    clases = work / 'classes'
    clases.mkdir()
    fuentes = sorted((JAVA / 'src').rglob('*.java')) + sorted(JAVA_SDL.rglob('*.java'))
    run('javac', '--release', '8', '-Xlint:-options', '-nowarn', '-encoding', 'UTF-8', '-classpath', android_jar,
        '-d', clases, *fuentes)
    jar = work / 'classes.jar'
    with zipfile.ZipFile(jar, 'w') as z:
        for f in sorted(clases.rglob('*.class')):
            z.write(f, f.relative_to(clases).as_posix())
    dex = work / 'dex'
    dex.mkdir()
    run('java', '-cp', bt / 'lib/d8.jar', 'com.android.tools.r8.D8', '--release', '--min-api', MIN_API,
        '--lib', android_jar, '--output', dex, jar)

    # recursos y manifiesto (sin --debug-mode: un APK depurable va mas lento en ART)
    recursos = work / 'res.zip'
    run(bt / 'aapt2', 'compile', '--dir', JAVA / 'res', '-o', recursos)
    crudo, alineado = work / 'raw.apk', work / 'aligned.apk'
    run(bt / 'aapt2', 'link', '-I', android_jar, '--manifest',
        manifiesto(work / 'AndroidManifest.xml', a.paquete, a.nombre, a.version), '-o', crudo, recursos)

    with zipfile.ZipFile(crudo, 'a') as z:
        for f in sorted(dex.glob('classes*.dex')):
            z.write(f, f.name, zipfile.ZIP_DEFLATED)
        for nombre, ruta in libs:
            z.write(ruta, nombre, zipfile.ZIP_STORED)  # sin comprimir: extractNativeLibs="false"
        controles = ROOT / 'assets/controls'
        for ruta in sorted([controles / 'controls_manifest.json', *(controles / 'layouts').glob('*.json'),
                            *(controles / 'layouts_movil').glob('*.json'),
                            *(controles / 'themes').glob('*.json'), *(controles / 'png/256').glob('*.png')]):
            z.write(ruta, 'assets/controls/' + ruta.relative_to(controles).as_posix(),
                    zipfile.ZIP_STORED if ruta.suffix == '.png' else zipfile.ZIP_DEFLATED)
        # el diseno nuevo de los botones (tema "gta"), si esta en el repo
        import json
        mapa = json.loads((controles / 'gta_design.json').read_text(encoding='utf-8'))
        origen = ROOT / mapa['source']
        for accion, archivo in sorted(mapa['icons'].items()):
            if (origen / archivo).exists():
                z.write(origen / archivo, f'assets/controls/gta/{accion}.png', zipfile.ZIP_STORED)

    run(bt / 'zipalign', '-f', '-P', '16', '4', crudo, alineado)
    if not a.keystore.exists():
        a.keystore.parent.mkdir(parents=True, exist_ok=True)
        run('keytool', '-genkeypair', '-storetype', 'PKCS12', '-keystore', a.keystore, '-storepass', 'android',
            '-keypass', 'android', '-alias', 'androiddebugkey', '-keyalg', 'RSA', '-keysize', '2048',
            '-validity', '10000', '-dname', 'CN=Android Debug,O=Android,C=US')
    a.salida.parent.mkdir(parents=True, exist_ok=True)
    run(bt / 'apksigner', 'sign', '--ks', a.keystore, '--ks-pass', 'pass:android', '--out', a.salida, alineado)
    run(bt / 'zipalign', '-c', '-P', '16', '4', a.salida)
    run(bt / 'apksigner', 'verify', a.salida)
    print(f'{a.salida}: {a.salida.stat().st_size // (1024 * 1024)} MB')


if __name__ == '__main__':
    main()
