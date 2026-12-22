#!/usr/bin/env node
import fs from 'node:fs';
import path from 'node:path';

const args = process.argv.slice(2);
const dryRun = args.includes('--dry-run');
const jsonOutput = args.includes('--json');
const setIdx = args.indexOf('--set');
const explicitVersion = setIdx !== -1 ? args[setIdx + 1] : null;
const bumpType = args.includes('--major')
  ? 'major'
  : args.includes('--minor')
    ? 'minor'
    : 'patch';

const root = process.cwd();

function readIfExists(relPath) {
  const full = path.join(root, relPath);
  return fs.existsSync(full) ? fs.readFileSync(full, 'utf8') : null;
}

function writeIfChanged(relPath, nextContent, changedFiles) {
  const full = path.join(root, relPath);
  if (!fs.existsSync(full)) return;
  const prev = fs.readFileSync(full, 'utf8');
  if (prev !== nextContent) {
    if (!dryRun) {
      fs.writeFileSync(full, nextContent, 'utf8');
    }
    changedFiles.push(relPath);
  }
}

function bumpSemver(version, kind) {
  const m = version.match(/^(\d+)\.(\d+)\.(\d+)$/);
  if (!m) {
    throw new Error(`Invalid semver version: "${version}"`);
  }
  const major = Number(m[1]);
  const minor = Number(m[2]);
  const patch = Number(m[3]);
  if (kind === 'major') return `${major + 1}.0.0`;
  if (kind === 'minor') return `${major}.${minor + 1}.0`;
  return `${major}.${minor}.${patch + 1}`;
}

function versionToSlug(version) {
  return version.replace(/[^0-9]/g, '');
}

function incrementPluginCode(code) {
  const m = code.match(/^([A-Za-z0-9]{2})([0-9A-Za-z]{2})$/);
  if (!m) return 'ML27';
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

// Detect current version & PLUGIN_CODE from CMakeLists.txt
const primaryCmakeRel = fs.existsSync(path.join(root, 'vst3/CMakeLists.txt'))
  ? 'vst3/CMakeLists.txt'
  : 'CMakeLists.txt';
const primaryCmake = readIfExists(primaryCmakeRel);

if (!primaryCmake) {
  throw new Error('Could not find CMakeLists.txt or vst3/CMakeLists.txt');
}

const versionMatch = primaryCmake.match(/project\(MeLuadyne\s+VERSION\s+(\d+\.\d+\.\d+)\)/);
if (!versionMatch) {
  throw new Error(`Could not detect current version in ${primaryCmakeRel}`);
}

const currentVersion = versionMatch[1];
const nextVersion = explicitVersion || bumpSemver(currentVersion, bumpType);
if (!/^\d+\.\d+\.\d+$/.test(nextVersion)) {
  throw new Error(`Target version must be X.Y.Z, got "${nextVersion}"`);
}

const codeMatch = primaryCmake.match(/PLUGIN_CODE\s+([A-Za-z0-9]{4})/);
const currentPluginCode = codeMatch ? codeMatch[1] : 'ML26';
const nextPluginCode =
  nextVersion === currentVersion ? currentPluginCode : incrementPluginCode(currentPluginCode);

const currentSlug = versionToSlug(currentVersion);
const nextSlug = versionToSlug(nextVersion);

const changedFiles = [];

// 1. Update CMakeLists.txt files
for (const rel of ['CMakeLists.txt', 'vst3/CMakeLists.txt']) {
  const content = readIfExists(rel);
  if (!content) continue;
  const updated = content
    .replace(
      /project\(MeLuadyne\s+VERSION\s+\d+\.\d+\.\d+\)/g,
      `project(MeLuadyne VERSION ${nextVersion})`
    )
    .replace(/PLUGIN_CODE\s+[A-Za-z0-9]{4}/g, `PLUGIN_CODE ${nextPluginCode}`)
    .replace(
      /(BUNDLE_ID\s+"com\.[^"]+\.v)\d+(")/g,
      `$1${nextSlug}$2`
    );
  writeIfChanged(rel, updated, changedFiles);
}

// 2. Update C++ PluginEditor version badges
for (const rel of ['Source/PluginEditor.cpp', 'vst3/Source/PluginEditor.cpp']) {
  const content = readIfExists(rel);
  if (!content) continue;
  const updated = content
    .replace(/MeLuadyne v\d+\.\d+\.\d+ \(ARA2 VST3\)/g, `MeLuadyne v${nextVersion} (ARA2 VST3)`)
    .replace(/(g\.drawText\("v)\d+\.\d+\.\d+(",\s*rx\s*-)/g, `$1${nextVersion}$2`);
  writeIfChanged(rel, updated, changedFiles);
}

// 3. Update local build scripts
for (const rel of ['build_windows.bat', 'vst3/build_windows.bat']) {
  const content = readIfExists(rel);
  if (!content) continue;
  const updated = content.replace(/set VERSION=\d+\.\d+\.\d+/g, `set VERSION=${nextVersion}`);
  writeIfChanged(rel, updated, changedFiles);
}

for (const rel of ['build_macos.sh', 'vst3/build_macos.sh']) {
  const content = readIfExists(rel);
  if (!content) continue;
  const updated = content.replace(/VERSION="\d+\.\d+\.\d+"/g, `VERSION="${nextVersion}"`);
  writeIfChanged(rel, updated, changedFiles);
}

// 4. Update README build instructions
for (const rel of ['README_GITHUB_BUILD.md', 'vst3/README_GITHUB_BUILD.md']) {
  const content = readIfExists(rel);
  if (!content) continue;
  const updated = content
    .replace(new RegExp(`v${currentVersion.replace(/\./g, '\\.')}`, 'g'), `v${nextVersion}`)
    .replace(new RegExp(`\\b${currentPluginCode}\\b`, 'g'), nextPluginCode)
    .replace(new RegExp(`\\bv${currentSlug}\\b`, 'g'), `v${nextSlug}`);
  writeIfChanged(rel, updated, changedFiles);
}

// 5. Update package.json
const pkgRaw = readIfExists('package.json');
if (pkgRaw) {
  const pkg = JSON.parse(pkgRaw);
  pkg.version = nextVersion;
  writeIfChanged('package.json', `${JSON.stringify(pkg, null, 2)}\n`, changedFiles);
}

// 6. Update web exporter defaults
const exporterRaw = readIfExists('src/utils/vstExporter.ts');
if (exporterRaw) {
  const updated = exporterRaw
    .replace(
      /export const LATEST_VST_VERSION = '\d+\.\d+\.\d+';/g,
      `export const LATEST_VST_VERSION = '${nextVersion}';`
    )
    .replace(
      /export const LATEST_PLUGIN_CODE = '[A-Za-z0-9]{4}';/g,
      `export const LATEST_PLUGIN_CODE = '${nextPluginCode}';`
    )
    .replace(
      /if \(!m\) return '\d+\.\d+\.\d+';/g,
      `if (!m) return '${nextVersion}';`
    );
  writeIfChanged('src/utils/vstExporter.ts', updated, changedFiles);
}

// 7. Update GitHub workflow fallback version if present
const wfRaw = readIfExists('.github/workflows/build-ara-vst3.yml');
if (wfRaw) {
  const updated = wfRaw
    .replace(
      /if \[ -z "\$VER" \]; then VER="\d+\.\d+\.\d+"; fi/g,
      `if [ -z "$VER" ]; then VER="${nextVersion}"; fi`
    )
    .replace(
      /if \[ -z "\$OLD_VER" \]; then OLD_VER="\d+\.\d+\.\d+"; fi/g,
      `if [ -z "$OLD_VER" ]; then OLD_VER="${nextVersion}"; fi`
    );
  writeIfChanged('.github/workflows/build-ara-vst3.yml', updated, changedFiles);
}

// 8. Update web menu bar version badge
const menuBarRaw = readIfExists('src/components/MelodyneMenuBar.tsx');
if (menuBarRaw) {
  const updated = menuBarRaw.replace(
    /(\s+)v\d+\.\d+\.\d+(\s*<\/span>\s*<\/div>\s*<\/div>\s*\);\s*};)/g,
    `$1v${nextVersion}$2`
  );
  writeIfChanged('src/components/MelodyneMenuBar.tsx', updated, changedFiles);
}

// 9. Update offline service worker cache version
const swRaw = readIfExists('public/sw.js');
if (swRaw) {
  const updated = swRaw.replace(
    /const CACHE_NAME = 'meluadyne-offline-v\d+\.\d+\.\d+';/g,
    `const CACHE_NAME = 'meluadyne-offline-v${nextVersion}';`
  );
  writeIfChanged('public/sw.js', updated, changedFiles);
}

const result = {
  previousVersion: currentVersion,
  version: nextVersion,
  previousPluginCode: currentPluginCode,
  pluginCode: nextPluginCode,
  bundleSlug: `v${nextSlug}`,
  changedFiles,
  dryRun,
};

// Write to GITHUB_OUTPUT when running in GitHub Actions
if (process.env.GITHUB_OUTPUT && !dryRun) {
  const lines = [
    `previous_version=${result.previousVersion}`,
    `version=${result.version}`,
    `plugin_code=${result.pluginCode}`,
    `bundle_slug=${result.bundleSlug}`,
  ];
  fs.appendFileSync(process.env.GITHUB_OUTPUT, `${lines.join('\n')}\n`, 'utf8');
}

if (jsonOutput) {
  console.log(JSON.stringify(result, null, 2));
} else {
  console.log(
    `${dryRun ? '[dry-run] ' : ''}Bumped MeLuadyne: v${currentVersion} (${currentPluginCode}) -> v${nextVersion} (${nextPluginCode}) [${changedFiles.length} files]`
  );
}
