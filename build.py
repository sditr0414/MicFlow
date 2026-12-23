"""Build MicFlow Lite for 64-bit Windows. Only Python's standard library is needed."""
import concurrent.futures
from datetime import datetime
import os
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / 'build'
VENDOR = ROOT / 'third_party'
VERSION = (ROOT / 'VERSION').read_text(encoding='ascii').strip()
if datetime.strptime(VERSION, '%y.%m.%d').strftime('%y.%m.%d') != VERSION:
    raise ValueError('VERSION must be a release date in YY.MM.DD format')
APP = BUILD / 'Windows'
PLUGIN = BUILD / 'VST3'


def run(*args, cwd=ROOT):
    subprocess.run(args, cwd=cwd, check=True)


def parallel(fn, sources):
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        return list(pool.map(fn, sources))


def audio():
    sources = ['pa/src/common/pa_' + s + '.c' for s in
               'allocation converters cpuload debugprint dither front process ringbuffer stream trace'.split()]
    sources += ['pa/src/os/win/pa_win_' + s + '.c' for s in 'coinitialize hostapis util version waveformat'.split()]
    sources += ['pa/src/hostapi/wasapi/pa_win_wasapi.c', 'pa/src/hostapi/asio/pa_asio.cpp',
                'pa/src/hostapi/asio/iasiothiscallresolver.cpp', 'ASIOSDK/common/asio.cpp',
                'ASIOSDK/host/asiodrivers.cpp', 'ASIOSDK/host/pc/asiolist.cpp']
    flags = ['-DPA_USE_WASAPI=1', '-DPA_USE_ASIO=1', '-DWIN32', '-DNDEBUG', '-D_WIN32_WINNT=0x0601',
             '-DWINVER=0x0601', '-O2', '-Ipa/include', '-Ipa/src/common', '-Ipa/src/os/win', '-IASIOSDK',
             '-IASIOSDK/common', '-IASIOSDK/host', '-IASIOSDK/host/pc']

    def compile_one(source):
        cc = ['g++.exe', '-std=gnu++17'] if source.endswith('.cpp') else ['gcc.exe', '-std=gnu11']
        obj = BUILD / (Path(source).stem + '.o')
        run(*cc, *flags, '-c', source, '-o', obj, cwd=VENDOR)
        return obj

    objects = parallel(compile_one, sources)
    run('g++.exe', '-static', '-s', '-shared', '-Wl,--no-insert-timestamp,--image-base,0x180000000,--dynamicbase,--nxcompat,--high-entropy-va', 'src/audio.def', *objects,
        '-lole32', '-luuid', '-lwinmm', '-lsetupapi', '-ladvapi32', '-o', APP / 'libportaudio64bit-asio.dll')


def dsp():
    units = ('denoise celt_lpc kiss_fft nnet nnet_default parse_lpcnet_weights pitch rnn rnnoise_tables '
             'rnnoise_data x86/x86cpu x86/x86_dnn_map x86/nnet_avx2 x86/nnet_sse4_1').split()

    def compile_one(unit):
        obj = BUILD / ('rn-' + Path(unit).name + '.o')
        extra = {'x86/nnet_avx2': ['-mavx2', '-mfma', '-mavx'], 'x86/nnet_sse4_1': ['-msse4.1']}
        run('gcc.exe', '-std=gnu11', '-O3', '-fno-math-errno', '-march=x86-64', '-DDISABLE_DEBUG_FLOAT',
            '-DCPU_INFO_BY_ASM', '-DRNN_ENABLE_X86_RTCD', '-Irnnoise/include', '-Irnnoise/src',
            *extra.get(unit, []), '-c', 'rnnoise/src/' + unit + '.c', '-o', obj, cwd=VENDOR)
        return obj

    run('gcc.exe', '-O3', '-march=x86-64', '-c', 'third_party/kissfft/kiss_fft.c', '-o', BUILD / 'fft.o')
    return [BUILD / 'fft.o', *parallel(compile_one, units)]


def write_version():
    # Windows uses three integer fields plus a revision. Strip leading zeros.
    numbers = ','.join(str(int(n)) for n in VERSION.split('.'))
    (BUILD / 'release.h').write_text(
        f'#define MF_VERSION "{VERSION}"\n'
        f'#define MF_TITLE L"MicFlow Lite {VERSION}"\n'
        f'#define MF_FILE_VERSION {numbers},0\n', encoding='ascii')


def target(plugin, objects, panel=False):
    res = BUILD / ('vst.res.o' if plugin else 'app.res.o')
    run('windres.exe', 'Plugin.rc' if plugin else 'Studio.rc', '-O', 'coff', '-o', res, cwd=ROOT / 'src')
    flags = ['-shared', '-DMICFLOW_VST3', '-Wl,--image-base,0x190000000'] if plugin else ['-mwindows', '-municode']
    exe = PLUGIN / 'MicFlow Lite.vst3' if plugin else APP / 'MicFlowLite.exe'
    if panel:
        flags.append('-DMICFLOW_STUDIO_TEST')
        exe = BUILD / 'panel' / 'MicFlowTest.exe'
    run('g++.exe', '-Isrc', '-Ithird_party', '-std=c++17', '-O3', '-fno-math-errno', '-march=x86-64',
        '-static', '-DLONG_CONTEXT', *flags, '-D_WIN32_WINNT=0x0601', '-DWINVER=0x0601', '-DUNICODE',
        '-D_UNICODE', 'src/Main.cpp' if plugin else 'src/Studio.cpp', *objects, res, '-o', exe, '-s',
        '-Wl,--no-insert-timestamp,--dynamicbase,--nxcompat,--high-entropy-va', '-lcrypt32', '-lcomdlg32', '-lwinmm', '-lavrt', '-lgdi32',
        '-luser32', '-lgdiplus', '-ldwrite', '-lole32', '-lshell32')


def package(folder):
    files = ['MicFlow Lite.vst3'] if folder == PLUGIN else ['MicFlowLite.exe', 'libportaudio64bit-asio.dll']
    if folder == APP:
        for f in [ROOT / 'assets/student.bin', *sorted((ROOT / 'assets/Presets').glob('*.vstpreset'))]:
            dest = folder / f.relative_to(ROOT / 'assets')
            dest.parent.mkdir(exist_ok=True)
            shutil.copyfile(f, dest)
            files.append(dest.relative_to(folder).as_posix())
    for name in ['LICENSE', 'NOTICE.md', 'THIRD_PARTY.txt']:
        if name == 'NOTICE.md':
            notice = (ROOT / name).read_text(encoding='utf-8')
            notice = notice.replace('/MicFlow/tree/main', f'/MicFlow/tree/v{VERSION}')
            (folder / name).write_bytes(notice.encode('utf-8'))
        else:
            shutil.copyfile(ROOT / name, folder / name)
        files.append(name)
    archive = BUILD / f'MicFlow-Lite-{VERSION}-{folder.name}-x64.zip'
    with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name in files:
            info = zipfile.ZipInfo(f'MicFlow Lite {VERSION} {folder.name}/{name}')
            z.writestr(info, (folder / name).read_bytes(), compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    print(archive)


def main():
    if os.name != 'nt' or not subprocess.check_output(['gcc.exe', '-dumpmachine']).startswith(b'x86_64-w64-mingw32'):
        sys.exit('Use x86_64-w64-mingw32 on Windows.')
    for folder in [APP, PLUGIN]:
        folder.mkdir(exist_ok=True, parents=True)
    write_version()
    audio()
    objects = dsp()
    parallel(lambda plugin: target(plugin, objects), [False, True])
    for folder in [APP, PLUGIN]:
        package(folder)
    if '--panel-test' in sys.argv:
        panel = BUILD / 'panel'
        shutil.copytree(APP, panel, dirs_exist_ok=True)
        target(False, objects, panel=True)


if __name__ == '__main__':
    main()
