"""APK del juego sobre sa_modern (org.resa.evolved): Java de android_sa/ y de SDL2, y las bibliotecas de native/sa.

El APK no lleva datos del juego: los lee de la memoria interna (carpeta reSA). Uso:
    python -I tools/build_sa_apk.py [--instalar] [--abi armeabi-v7a]
Las bibliotecas salen de `python -I tools/sa_android.py` (.build/sa-android): libmain.so (el juego) y libSDL2.so;
libc++_shared.so sale del NDK. Firma de depuracion.
"""
import argparse
import os
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_android as ba  # noqa: E402  (herramientas fijadas: SDK, NDK, JDK)

ROOT = ba.ROOT
JAVA = ROOT / 'android_sa'
JAVA_SDL = ROOT / 'upstream/SDL2/android-project/app/src/main/java'
BUILD = ROOT / '.build/sa-android'
NDK = Path(os.environ.get('LOCALAPPDATA', '')) / 'Android/Sdk/ndk/28.2.13676358'
SYSROOT_LIB = NDK / 'toolchains/llvm/prebuilt/windows-x86_64/sysroot/usr/lib'
# por ABI: la carpeta de las bibliotecas del motor, el triple del NDK (libc++_shared.so) y el APK
ABIS = {
    'arm64-v8a': (ROOT / '.build/sa-android', 'aarch64-linux-android', ROOT / 'dist/reSA-sa-arm64-debug.apk'),
    'armeabi-v7a': (ROOT / '.build/sa-android-v7a', 'arm-linux-androideabi', ROOT / 'dist/reSA-sa-armv7-debug.apk'),
}
LIBCXX = SYSROOT_LIB / 'aarch64-linux-android/libc++_shared.so'
SALIDA = ROOT / 'dist/reSA-sa-arm64-debug.apk'


def buscar_so(nombre):
    candidatos = sorted(BUILD.rglob(nombre), key=lambda p: p.stat().st_mtime, reverse=True)
    if not candidatos:
        raise SystemExit(f'Falta {nombre} en {BUILD}: compila antes con tools/sa_android.py')
    return candidatos[0]


def compilar_dex(work, bt, target, jdk):
    clases = work / 'classes'
    if clases.exists():
        shutil.rmtree(clases)
    clases.mkdir(parents=True)
    dex = work / 'dex'
    if dex.exists():
        shutil.rmtree(dex)
    dex.mkdir()
    fuentes = sorted((JAVA / 'src').rglob('*.java')) + sorted(JAVA_SDL.rglob('*.java'))
    ba.run(jdk / 'javac.exe', '--release', '8', '-Xlint:-options', '-nowarn', '-encoding', 'UTF-8', '-classpath', target,
           '-d', clases, *fuentes)
    jar = work / 'classes.jar'
    with zipfile.ZipFile(jar, 'w') as z:
        for f in sorted(clases.rglob('*.class')):
            ba.append_blob(z, f.relative_to(clases).as_posix(), f.read_bytes(), zipfile.ZIP_DEFLATED)
    ba.run(jdk / 'java.exe', '-cp', bt / 'lib/d8.jar', 'com.android.tools.r8.D8', '--min-api', ba.MIN_API,
           '--lib', target, '--output', dex, jar)
    return [(f.name, f.read_bytes()) for f in sorted(dex.glob('classes*.dex'))]


def iconos_gta(controles):
    """(accion, png) del diseno nuevo segun assets/controls/gta_design.json; a 256 px como mucho."""
    import io
    import json
    mapa = json.loads((controles / 'gta_design.json').read_text(encoding='utf-8'))
    origen = ROOT / mapa['source']
    try:
        from PIL import Image
    except ImportError:
        Image = None
    for accion, archivo in sorted(mapa['icons'].items()):
        ruta = origen / archivo
        if not ruta.exists():
            print(f'aviso: falta {ruta.name} (diseno nuevo de {accion}); se usa el icono viejo')
            continue
        datos = ruta.read_bytes()
        if Image is not None:
            with Image.open(ruta) as imagen:
                if max(imagen.size) > 256:
                    imagen = imagen.convert('RGBA')
                    imagen.thumbnail((256, 256), Image.LANCZOS)
                    salida = io.BytesIO()
                    imagen.save(salida, 'PNG', optimize=True)
                    datos = salida.getvalue()
        yield accion, datos


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--instalar', action='store_true', help='adb install -r y permiso de acceso a archivos')
    p.add_argument('--abi', default='arm64-v8a', choices=sorted(ABIS), help='armeabi-v7a: ARM de 32 bits, experimental')
    args = p.parse_args()
    global BUILD, LIBCXX, SALIDA
    BUILD, triple, SALIDA = ABIS[args.abi]
    LIBCXX = SYSROOT_LIB / triple / 'libc++_shared.so'
    bt, ndk_bin, target, jdk = ba.locate()
    work = ROOT / '.build/android-sa'
    work.mkdir(parents=True, exist_ok=True)

    # Sin informacion de depuracion; se conservan los simbolos para que los volcados de logcat salgan con nombres
    libs = []
    for nombre, origen in (('libmain.so', buscar_so('libmain.so')), ('libSDL2.so', buscar_so('libSDL2.so')),
                           ('libc++_shared.so', LIBCXX)):
        if args.abi == 'arm64-v8a':
            ba.elf_alignment(ndk_bin / 'llvm-readelf.exe', origen)
        destino = work / nombre
        ba.run(ndk_bin / 'llvm-strip.exe', '--strip-debug', '-o', destino, origen)
        libs.append((f'lib/{args.abi}/{nombre}', destino))

    dex = compilar_dex(work, bt, target, jdk)
    crudo, alineado = work / 'raw.apk', work / 'aligned.apk'
    # los recursos: el icono (android_sa/res)
    recursos = work / 'res.zip'
    ba.run(bt / 'aapt2.exe', 'compile', '--dir', JAVA / 'res', '-o', recursos)
    ba.run(bt / 'aapt2.exe', 'link', '-I', target, '--manifest', JAVA / 'AndroidManifest.xml', '--debug-mode',
           '-o', crudo, recursos)
    with zipfile.ZipFile(crudo, 'a') as z:
        for nombre, datos in dex:
            ba.append_blob(z, nombre, datos, zipfile.ZIP_DEFLATED)
        for nombre, ruta in libs:
            ba.append_blob(z, nombre, ruta.read_bytes(), zipfile.ZIP_STORED)
        # El mando tactil: las disposiciones, los temas y los iconos de 256 de assets/controls
        controles = ROOT / 'assets/controls'
        for ruta in sorted([controles / 'controls_manifest.json', *(controles / 'layouts').glob('*.json'),
                            *(controles / 'layouts_movil').glob('*.json'),
                            *(controles / 'themes').glob('*.json'), *(controles / 'png/256').glob('*.png')]):
            ba.append_blob(z, 'assets/controls/' + ruta.relative_to(controles).as_posix(), ruta.read_bytes(),
                           zipfile.ZIP_STORED if ruta.suffix == '.png' else zipfile.ZIP_DEFLATED)
        # El diseno nuevo (tema "gta"): botones completos de assets/new dessing, con el nombre de la accion
        for nombre, datos in iconos_gta(controles):
            ba.append_blob(z, f'assets/controls/gta/{nombre}.png', datos, zipfile.ZIP_STORED)
    ba.run(bt / 'zipalign.exe', '-f', '-P', '16', '4', crudo, alineado)
    keystore = ROOT / '.build/android/debug.keystore'
    if not keystore.exists():
        keystore.parent.mkdir(parents=True, exist_ok=True)
        ba.run(jdk / 'keytool.exe', '-genkeypair', '-storetype', 'PKCS12', '-keystore', keystore, '-storepass', 'android',
               '-keypass', 'android', '-alias', 'androiddebugkey', '-keyalg', 'RSA', '-keysize', '2048',
               '-validity', '10000', '-dname', 'CN=Android Debug,O=Android,C=US')
    SALIDA.parent.mkdir(exist_ok=True)
    firmador = [jdk / 'java.exe', '--enable-native-access=ALL-UNNAMED', '-jar', bt / 'lib/apksigner.jar']
    ba.run(*firmador, 'sign', '--ks', keystore, '--ks-pass', 'pass:android', '--v4-signing-enabled', 'false',
           '--out', SALIDA, alineado)
    for nombre, _ in libs:
        ba.same_alignment(SALIDA, bt / 'zipalign.exe', nombre)
    print(f'{SALIDA.name}: {SALIDA.stat().st_size // (1024 * 1024)} MB')
    if args.instalar:
        adb = shutil.which('adb') or str(Path(os.environ['LOCALAPPDATA']) / 'Android/Sdk/platform-tools/adb.exe')
        subprocess.run([adb, 'install', '-r', str(SALIDA)], check=True)
        subprocess.run([adb, 'shell', 'appops', 'set', 'org.resa.evolved', 'MANAGE_EXTERNAL_STORAGE', 'allow'], check=False)


if __name__ == '__main__':
    main()
