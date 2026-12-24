#!/bin/bash
# Paquete de macOS. Uso: macos.sh <carpeta dist> <version> <salida.pkg>
set -euo pipefail
DIST=$1 VERSION=$2 OUT=$3
ROOT=$(mktemp -d)
mkdir -p "$ROOT/Library/Audio/Plug-Ins/VST3" "$ROOT/Library/Audio/Plug-Ins/Components" "$ROOT/Applications"
ditto "$DIST/VST3/Vacuum Riot.vst3" "$ROOT/Library/Audio/Plug-Ins/VST3/Vacuum Riot.vst3"
ditto "$DIST/AU/Vacuum Riot.component" "$ROOT/Library/Audio/Plug-Ins/Components/Vacuum Riot.component"
ditto "$DIST/Standalone/Vacuum Riot.app" "$ROOT/Applications/Vacuum Riot.app"
# Sin esto macOS podria "reubicar" el plugin sobre otra copia existente
PLIST=$(mktemp -d)/components.plist
pkgbuild --analyze --root "$ROOT" "$PLIST"
# Solo las aplicaciones traen esta clave; los plugins no.
for i in 0 1 2; do
  if /usr/libexec/PlistBuddy -c "Print :$i:BundleIsRelocatable" "$PLIST" >/dev/null 2>&1; then
    /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$PLIST"
  fi
done
plutil -p "$PLIST"
pkgbuild --root "$ROOT" --component-plist "$PLIST" --identifier com.vacuumriot.pkg --version "$VERSION" --install-location / "$OUT"
