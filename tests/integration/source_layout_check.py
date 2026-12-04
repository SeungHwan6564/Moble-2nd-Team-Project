"""Verify runtime relocation and preserved originals; no devices, Git or network."""
from pathlib import Path
import hashlib
import json

ROOT = Path(__file__).resolve().parents[2]


def main():
    manifest = json.loads((ROOT / 'tests/fixtures/source_layout_20261023.json').read_text(encoding='utf-8'))
    updates = json.loads((ROOT / "tests/fixtures/approved_source_updates_20261024.json").read_text(encoding="utf-8"))
    # Keep the original relocation and upstream publication records intact.
    # Only the explicitly reviewed continuous/environment combination is newer.
    updates.update(json.loads((ROOT / "tests/fixtures/approved_local_combination_20261025.json").read_text(encoding="utf-8")))
    checked = 0
    for row in manifest['moves']:
        destination = (ROOT / row['to']).resolve()
        assert destination.is_relative_to(ROOT), row['to']
        assert destination.is_file(), row['to']
        data = destination.read_bytes()
        actual = hashlib.sha256(data).hexdigest()
        normalized = hashlib.sha256(data.replace(b'\r\n', b'\n')).hexdigest()
        # Preserve the original relocation evidence while checking explicitly
        # recorded, reviewed changes made after the relocation.
        expected = row.get('current_sha256', row['sha256'])
        expected_normalized = row.get('current_normalized_sha256', row['normalized_sha256'])
        if actual != expected and normalized != expected_normalized:
            update = updates.get(row['to'])
            assert update and update['original_sha256'] == row['sha256'], row['to']
            assert update['original_normalized_sha256'] == row['normalized_sha256'], row['to']
            assert actual == update['sha256'] or normalized == update['sha256'], row['to']
        checked += 1
    cmake = (ROOT / 'integration/pc/CMakeLists.txt').read_text(encoding='utf-8')
    assert 'set(VISION "${ROOT}/vision/runtime")' in cmake
    assert 'vision/top_yolo/opencv_memory_api' not in cmake
    controller = (ROOT / 'arduino/integration/main_aux_sorting/MainAuxController.cpp').read_text(encoding='utf-8')
    for relative in ('../../bench/main_sorting_test/main_sorting_test.ino',
                     '../../../sorting/bench/aux_sensorless_main_bridge_D11/aux_sensorless_main_bridge_D11.ino'):
        assert relative in controller
        assert (ROOT / 'arduino/integration/main_aux_sorting' / relative).is_file()
    for directory in ('vision/camera', 'vision/side_opencv', 'vision/top_yolo/opencv_memory_api',
                      'arduino/manual_v03_20261023'):
        for extension in ('*.cpp', '*.ino'):
            sources = [p for p in (ROOT / directory).rglob(extension)
                       if 'build' not in p.relative_to(ROOT).parts]
            assert not sources, directory
    print(f'PASS {checked} relocation/source hashes; canonical MAIN/AUX/vision references; no device or network access')


if __name__ == '__main__':
    main()
