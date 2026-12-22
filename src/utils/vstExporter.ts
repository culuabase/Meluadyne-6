import JSZip from 'jszip';
import { VstExportConfig } from '../types/pitch';
import araDocumentCppRaw from '../../vst3/Source/AraDocument.cpp?raw';
import araDocumentHRaw from '../../vst3/Source/AraDocument.h?raw';
import pitchEngineCppRaw from '../../vst3/Source/PitchEngine.cpp?raw';
import pitchEngineHRaw from '../../vst3/Source/PitchEngine.h?raw';
import pluginEditorCppRaw from '../../vst3/Source/PluginEditor.cpp?raw';
import pluginEditorHRaw from '../../vst3/Source/PluginEditor.h?raw';
import pluginProcessorCppRaw from '../../vst3/Source/PluginProcessor.cpp?raw';
import pluginProcessorHRaw from '../../vst3/Source/PluginProcessor.h?raw';

export interface GeneratedVstFile {
  path: string;
  language: 'cmake' | 'cpp' | 'markdown' | 'bash' | 'batch' | 'yaml';
  content: string;
}

export const LATEST_VST_VERSION = '1.2.6';
export const LATEST_PLUGIN_CODE = 'ML27';

function sanitizeIdentifier(raw: string): string {
  const cleaned = raw
    .normalize('NFD')
    .replace(/[\u0300-\u036f]/g, '')
    .replace(/đ/g, 'd')
    .replace(/Đ/g, 'D')
    .replace(/[^a-zA-Z0-9]/g, '');
  return cleaned.length > 0 ? cleaned : 'MeLuadyne';
}

const VST_VERSION_KEY = 'meluadyne_vst_export_version_v2';
const VST_PLUGIN_CODE_KEY = 'meluadyne_vst_export_code_v2';

function compareSemver(a: string, b: string): number {
  const pa = a.split('.').map(Number);
  const pb = b.split('.').map(Number);
  for (let i = 0; i < 3; i++) {
    const diff = (pa[i] || 0) - (pb[i] || 0);
    if (diff !== 0) return diff;
  }
  return 0;
}

export function incrementPluginCode(code: string): string {
  const m = code.match(/^([A-Za-z0-9]{2})([0-9A-Za-z]{2})$/);
  if (!m) return LATEST_PLUGIN_CODE;
  const prefix = m[1];
  const suffix = m[2].toUpperCase();
  if (/^\d{2}$/.test(suffix)) {
    const n = Number(suffix);
    if (n < 99) return `${prefix}${String(n + 1).padStart(2, '0')}`;
    return `${prefix}A0`;
  }
  const parsed = parseInt(suffix, 36);
  const next = (parsed + 1) % (36 * 36);
  return `${prefix}${next.toString(36).toUpperCase().padStart(2, '0')}`;
}

export function loadSavedVstVersion(): string {
  try {
    const saved = localStorage.getItem(VST_VERSION_KEY);
    if (saved && /^\d+\.\d+\.\d+$/.test(saved) && compareSemver(saved, LATEST_VST_VERSION) >= 0) {
      return saved;
    }
  } catch {
    // ignore storage errors
  }
  return LATEST_VST_VERSION;
}

export function loadSavedPluginCode(): string {
  try {
    const savedVer = localStorage.getItem(VST_VERSION_KEY);
    const savedCode = localStorage.getItem(VST_PLUGIN_CODE_KEY);
    if (
      savedVer &&
      /^\d+\.\d+\.\d+$/.test(savedVer) &&
      compareSemver(savedVer, LATEST_VST_VERSION) >= 0 &&
      savedCode &&
      /^[A-Za-z0-9]{4}$/.test(savedCode)
    ) {
      return savedCode;
    }
  } catch {
    // ignore storage errors
  }
  return LATEST_PLUGIN_CODE;
}

export function incrementPatchVersion(version: string): string {
  const m = version.match(/^(\d+)\.(\d+)\.(\d+)$/);
  if (!m) return '1.2.6';
  const major = Number(m[1]);
  const minor = Number(m[2]);
  const patch = Number(m[3]) + 1;
  return `${major}.${minor}.${patch}`;
}

export function saveNextVstVersion(currentVersion: string, currentPluginCode = LATEST_PLUGIN_CODE): string {
  const next = incrementPatchVersion(currentVersion);
  const nextCode = incrementPluginCode(currentPluginCode);
  try {
    localStorage.setItem(VST_VERSION_KEY, next);
    localStorage.setItem(VST_PLUGIN_CODE_KEY, nextCode);
  } catch {
    // ignore storage errors
  }
  return next;
}

function makeTimestampSlug(date = new Date()): string {
  const pad = (n: number) => String(n).padStart(2, '0');
  return `${date.getFullYear()}${pad(date.getMonth() + 1)}${pad(date.getDate())}-${pad(date.getHours())}${pad(date.getMinutes())}${pad(date.getSeconds())}`;
}

function sanitizeFourCC(raw: string, fallback: string): string {
  const cleaned = raw.replace(/[^a-zA-Z0-9]/g, '');
  if (cleaned.length >= 4) return cleaned.slice(0, 4);
  return (cleaned + fallback).slice(0, 4);
}

function versionToBundleSlug(version: string): string {
  return version.replace(/[^a-zA-Z0-9]/g, '');
}

export function generateJuceVstProjectFiles(config: VstExportConfig): GeneratedVstFile[] {
  const targetName = sanitizeIdentifier(config.pluginName);
  const version = (config.version || LATEST_VST_VERSION).trim();
  const versionSlug = versionToBundleSlug(version) || '110';
  const mfgCode = sanitizeFourCC(config.manufacturerCode, 'LocA');
  const plugCode = sanitizeFourCC(config.pluginCode, 'ML11');
  const isAra = config.enableAra2;
  const productName = `${targetName}_v${version}`;

  const cmake = `cmake_minimum_required(VERSION 3.22)
project(${targetName} VERSION ${version})

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Versioned folder & plugin naming so multiple versions never overwrite or collide in Cubase
set(MELUADYNE_VERSION_TAG "v\${PROJECT_VERSION}")
set(MELUADYNE_PRODUCT_NAME "${targetName}_\${MELUADYNE_VERSION_TAG}")

# JUCE 7.0.12 (supports offline -DJUCE_DIR=/path/to/JUCE or FetchContent for GitHub Actions)
if(DEFINED JUCE_DIR AND EXISTS "\${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(\${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 7.0.12
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()
${
  isAra
    ? `
# Celemony ARA_SDK 2.2.0 (required for Cubase ARA2 Extension like Melodyne!)
if(DEFINED ARA_SDK_DIR AND EXISTS "\${ARA_SDK_DIR}/ARA_Library")
    juce_set_ara_sdk_path("\${ARA_SDK_DIR}")
else()
    include(FetchContent)
    FetchContent_Declare(
        ARA_SDK
        GIT_REPOSITORY https://github.com/Celemony/ARA_SDK.git
        GIT_TAG releases/2.2.0
        GIT_SHALLOW TRUE
    )
    FetchContent_GetProperties(ARA_SDK)
    if(NOT ara_sdk_POPULATED)
        FetchContent_Populate(ARA_SDK)
    endif()
    juce_set_ara_sdk_path("\${ara_sdk_SOURCE_DIR}")
endif()
`
    : ''
}
juce_add_plugin(${targetName}
    COMPANY_NAME "${config.manufacturer}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT ${config.includeMidiOut ? 'TRUE' : 'FALSE'}
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE ${mfgCode}
    PLUGIN_CODE ${plugCode}
    FORMATS VST3
    VST3_CATEGORIES Fx PitchShift Vocal
    PRODUCT_NAME "\${MELUADYNE_PRODUCT_NAME}"
    BUNDLE_ID "com.${config.manufacturer.toLowerCase().replace(/[^a-z0-9]/g, '') || 'localaudio'}.${targetName.toLowerCase()}.v${versionSlug}"${
      isAra
        ? `
    IS_ARA_EFFECT TRUE
    ARA_ANALYSIS_TYPES kARAContentTypeNotes kARAContentTypeTempoEntries kARAContentTypeBarSignatures kARAContentTypeKeySignatures
    ARA_TRANSFORMATION_FLAGS kARAPlaybackTransformationTimestretch kARAPlaybackTransformationTimestretchReflectingTempo`
        : ''
    }
)

juce_generate_juce_header(${targetName})

target_sources(${targetName}
    PRIVATE
        Source/PitchEngine.h
        Source/PitchEngine.cpp${
          isAra
            ? `
        Source/AraDocument.h
        Source/AraDocument.cpp`
            : ''
        }
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
)

target_compile_definitions(${targetName}
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_compile_options(${targetName}
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/utf-8>
)

target_link_libraries(${targetName}
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
`;

  // Patch version badge in PluginEditor.cpp so UI matches exported config version
  const editorCpp = pluginEditorCppRaw
    .replace(/MeLuadyne v\d+\.\d+\.\d+ \(ARA2 VST3\)/g, `MeLuadyne v${version} (ARA2 VST3)`)
    .replace(/(g\.drawText\("v)\d+\.\d+\.\d+(",\s*rx\s*-)/g, `$1${version}$2`);

  const githubWorkflow = `name: Build ${config.pluginName} (${isAra ? 'ARA2 ' : ''}VST3 for Cubase)

on:
  push:
    branches: [ main, master ]
    tags: [ 'v*' ]
  workflow_dispatch:
    inputs:
      bump_type:
        description: 'Version bump type (patch / minor / major / none)'
        required: false
        default: 'patch'
        type: choice
        options:
          - patch
          - minor
          - major
          - none

permissions:
  contents: write

concurrency:
  group: build-vst3-\${{ github.ref }}
  cancel-in-progress: true

jobs:
  build:
    name: Build \${{ matrix.os_label }}
    if: \${{ !contains(github.event.head_commit.message, '[skip ci]') }}
    runs-on: \${{ matrix.os }}
    strategy:
      fail-fast: false
      matrix:
        include:
          - os: windows-2022
            os_label: Windows_x64
            generator_args: -G "Visual Studio 17 2022" -A x64
            vst3_glob: build/${targetName}_artefacts/Release/VST3/*.vst3
            install_path: 'C:\\Program Files\\Common Files\\VST3'

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4
        with:
          fetch-depth: 0
          token: \${{ secrets.GITHUB_TOKEN }}

      - name: Setup Node.js (for auto version bump)
        uses: actions/setup-node@v4
        with:
          node-version: '22'

      - name: Auto-bump version & detect CMake source directory
        id: meta
        shell: bash
        run: |
          if [ -f "vst3/CMakeLists.txt" ]; then
            SRC_DIR="vst3"
          else
            SRC_DIR="."
          fi
          BUMP_TYPE="\${{ github.event.inputs.bump_type }}"
          if [ -z "$BUMP_TYPE" ]; then BUMP_TYPE="patch"; fi
          if [[ "\${{ github.ref }}" == refs/tags/v* ]] || [ "$BUMP_TYPE" = "none" ]; then
            VER=$(grep -Eo 'project\\(${targetName} VERSION [0-9]+\\.[0-9]+\\.[0-9]+\\)' "\${SRC_DIR}/CMakeLists.txt" | grep -Eo '[0-9]+\\.[0-9]+\\.[0-9]+' || true)
            if [ -z "$VER" ]; then VER="${version}"; fi
            DID_BUMP="false"
          else
            if [ -f "scripts/bump-version.mjs" ]; then
              node scripts/bump-version.mjs "--\${BUMP_TYPE}"
            fi
            VER=$(grep -Eo 'project\\(${targetName} VERSION [0-9]+\\.[0-9]+\\.[0-9]+\\)' "\${SRC_DIR}/CMakeLists.txt" | grep -Eo '[0-9]+\\.[0-9]+\\.[0-9]+' || true)
            if [ -z "$VER" ]; then VER="${version}"; fi
            DID_BUMP="true"
          fi
          PKG_NAME="${targetName}_v\${VER}_${isAra ? 'ARA2_' : ''}VST3_\${{ matrix.os_label }}"
          echo "src_dir=\${SRC_DIR}" >> "$GITHUB_OUTPUT"
          echo "version=\${VER}" >> "$GITHUB_OUTPUT"
          echo "pkg_name=\${PKG_NAME}" >> "$GITHUB_OUTPUT"
          echo "did_bump=\${DID_BUMP}" >> "$GITHUB_OUTPUT"

      - name: Commit bumped version back to GitHub
        if: \${{ steps.meta.outputs.did_bump == 'true' && (github.ref == 'refs/heads/main' || github.ref == 'refs/heads/master') }}
        shell: bash
        run: |
          git config user.name "github-actions[bot]"
          git config user.email "41898282+github-actions[bot]@users.noreply.github.com"
          git add -A
          if ! git diff --cached --quiet; then
            git commit -m "chore(release): auto-bump ${targetName} to v\${{ steps.meta.outputs.version }} [skip ci]"
            git push origin "HEAD:\${{ github.ref_name }}" || echo "::warning::Could not push auto-bump commit back to \${{ github.ref_name }}"
          fi

      - name: Configure CMake (JUCE 7.0.12${isAra ? ' + ARA_SDK 2.2.0' : ''})
        shell: bash
        run: |
          cmake -S "\${{ steps.meta.outputs.src_dir }}" -B build \${{ matrix.generator_args }} -DCMAKE_BUILD_TYPE=Release

      - name: Build VST3 (Release)
        shell: bash
        run: |
          cmake --build build --config Release --parallel

      - name: Package versioned folder and ZIP artifact
        shell: bash
        run: |
          PKG_DIR="dist/\${{ steps.meta.outputs.pkg_name }}"
          mkdir -p "$PKG_DIR"
          cp -r \${{ matrix.vst3_glob }} "$PKG_DIR/"
          echo "${targetName} v\${{ steps.meta.outputs.version }} (\${{ matrix.os_label }})" > "$PKG_DIR/VERSION.txt"
          ls -la "$PKG_DIR"

      - name: Upload \${{ steps.meta.outputs.pkg_name }}.zip
        uses: actions/upload-artifact@v4
        with:
          name: \${{ steps.meta.outputs.pkg_name }}
          path: dist/\${{ steps.meta.outputs.pkg_name }}/
          if-no-files-found: error
          retention-days: 30
`;

  const winBat = `@echo off
set VERSION=${version}
set PKG_DIR=${targetName}_v%VERSION%_${isAra ? 'ARA2_' : ''}VST3_Windows_x64
echo === Building ${targetName} v%VERSION% (${isAra ? 'ARA2 ' : ''}VST3 for Cubase) ===
cmake -B build_v%VERSION% -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build_v%VERSION% --config Release --parallel
if not exist "%PKG_DIR%" mkdir "%PKG_DIR%"
xcopy /E /I /Y "build_v%VERSION%\\${targetName}_artefacts\\Release\\VST3\\${productName}.vst3" "%PKG_DIR%\\${productName}.vst3\\"
echo Done! Copy "%PKG_DIR%\\${productName}.vst3" vao C:\\Program Files\\Common Files\\VST3\\
pause
`;

  const macSh = `#!/usr/bin/env bash
set -e
VERSION="${version}"
PKG_DIR="${targetName}_v\${VERSION}_${isAra ? 'ARA2_' : ''}VST3_macOS_Universal"
echo "=== Building ${targetName} v\${VERSION} (${isAra ? 'ARA2 ' : ''}VST3 for Cubase macOS) ==="
cmake -B "build_v\${VERSION}" -G Xcode -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build "build_v\${VERSION}" --config Release -j
mkdir -p "$PKG_DIR"
cp -r "build_v\${VERSION}/${targetName}_artefacts/Release/VST3/${productName}.vst3" "$PKG_DIR/"
echo "Done! Copy \${PKG_DIR}/${productName}.vst3 vao ~/Library/Audio/Plug-Ins/VST3/"
`;

  const readme = `# Hướng dẫn build ${config.pluginName} v${version} (${isAra ? 'ARA2 ' : ''}VST3 cho Cubase) trên GitHub

Mỗi bản update tự động đổi tên **cả thư mục \`.vst3\` lẫn file \`.zip\`** theo version để không bị trùng hay ghi đè/xóa mất bản cũ:
- File tải về từ GitHub Actions: \`${targetName}_v${version}_${isAra ? 'ARA2_' : ''}VST3_Windows_x64.zip\`
- Thư mục plugin bên trong: \`${productName}.vst3\`
- Mã \`PLUGIN_CODE\`: \`${plugCode}\` (cài song song cùng các bản cũ được!)

## Các bước build trên GitHub
1. Giải nén file ZIP này và push toàn bộ lên repo GitHub (đảm bảo có cả \`.github/workflows/build-ara-vst3.yml\`).
2. Vào tab **Actions** → chọn workflow đang chạy → chờ dấu tích xanh.
3. Tải artifact **\`${targetName}_v${version}_${isAra ? 'ARA2_' : ''}VST3_Windows_x64.zip\`**.
4. Copy thư mục **\`${productName}.vst3\`** vào:
   - **Windows**: \`C:\\Program Files\\Common Files\\VST3\\\`
   - **macOS**: \`~/Library/Audio/Plug-Ins/VST3/\`
5. Mở Cubase → **Studio → VST Plug-in Manager → Rescan** → ${
    isAra
      ? `chọn Audio Event vocal → **Audio → Extensions → ${productName}**.`
      : `mở Insert FX chọn **${productName}**.`
  }
`;

  const files: GeneratedVstFile[] = [
    { path: 'README_GITHUB_BUILD.md', language: 'markdown', content: readme },
  ];

  if (config.includeGithubWorkflow) {
    files.push({ path: '.github/workflows/build-ara-vst3.yml', language: 'yaml', content: githubWorkflow });
  }

  files.push(
    { path: 'CMakeLists.txt', language: 'cmake', content: cmake },
    { path: 'Source/PitchEngine.h', language: 'cpp', content: pitchEngineHRaw },
    { path: 'Source/PitchEngine.cpp', language: 'cpp', content: pitchEngineCppRaw }
  );

  if (isAra) {
    files.push(
      { path: 'Source/AraDocument.h', language: 'cpp', content: araDocumentHRaw },
      { path: 'Source/AraDocument.cpp', language: 'cpp', content: araDocumentCppRaw }
    );
  }

  files.push(
    { path: 'Source/PluginProcessor.h', language: 'cpp', content: pluginProcessorHRaw },
    { path: 'Source/PluginProcessor.cpp', language: 'cpp', content: pluginProcessorCppRaw },
    { path: 'Source/PluginEditor.h', language: 'cpp', content: pluginEditorHRaw },
    { path: 'Source/PluginEditor.cpp', language: 'cpp', content: editorCpp },
    { path: 'build_windows.bat', language: 'batch', content: winBat },
    { path: 'build_macos.sh', language: 'bash', content: macSh }
  );

  return files;
}

export async function downloadJuceVstZip(
  config: VstExportConfig
): Promise<{ zipName: string; exportedVersion: string; nextVersion: string; nextPluginCode: string }> {
  const exportedVersion = config.version || LATEST_VST_VERSION;
  const exportedPluginCode = config.pluginCode || LATEST_PLUGIN_CODE;
  const files = generateJuceVstProjectFiles({
    ...config,
    version: exportedVersion,
    pluginCode: exportedPluginCode,
  });
  const zip = new JSZip();
  const baseName = sanitizeIdentifier(config.pluginName);
  const stamp = makeTimestampSlug();
  const folderName = `${baseName}_v${exportedVersion}_${stamp}`;
  const root = zip.folder(folderName);
  const nextPluginCode = incrementPluginCode(exportedPluginCode);
  if (!root) {
    return {
      zipName: `${folderName}.zip`,
      exportedVersion,
      nextVersion: saveNextVstVersion(exportedVersion, exportedPluginCode),
      nextPluginCode,
    };
  }

  for (const file of files) {
    root.file(file.path, file.content);
  }

  const blob = await zip.generateAsync({ type: 'blob' });
  const url = URL.createObjectURL(blob);
  const zipName = `${folderName}_${config.enableAra2 ? 'ARA2_' : ''}VST3_GitHub.zip`;
  const a = document.createElement('a');
  a.href = url;
  a.download = zipName;
  document.body.appendChild(a);
  a.click();
  document.body.removeChild(a);
  setTimeout(() => URL.revokeObjectURL(url), 1000);

  const nextVersion = saveNextVstVersion(exportedVersion, exportedPluginCode);
  return { zipName, exportedVersion, nextVersion, nextPluginCode };
}
