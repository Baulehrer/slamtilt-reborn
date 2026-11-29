#!/bin/sh
# Build all six Slamtilt Reborn release assets for the version in CMakeLists.txt.
#
#   tools/build-release.sh            # build into build/release-<version>/assets
#   tools/build-release.sh --publish  # additionally create the GitHub release v<version>
#
# Prerequisites: see packaging/README.md (Docker images slamtilt-mean-toolchain,
# slamtilt-windows-toolchain, slamtilt-arm64-toolchain, emscripten; generated sources,
# libxmp checkout and build/compat-context). The version is taken from
# project(... VERSION x.y.z) and written into the Windows installer.
# Output directories carry the version, so earlier releases are never overwritten.
set -eu
cd "$(dirname "$0")/.."
publish=0
[ "${1:-}" = --publish ] && publish=1

full=$(sed -n 's/^project(slamtilt_reborn VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
[ -n "$full" ] || { echo "No version in CMakeLists.txt" >&2; exit 1; }
version=${full%.0}
assets=build/release-$version/assets
linux=slamtilt-reborn-linux-x86_64-$version
windows_out=build/windows-release/artifacts-$version
uid=$(id -u):$(id -g)

[ ! -e "$assets" ] || { echo "$assets exists; remove it to rebuild" >&2; exit 1; }
[ -f "releases/v$version/RELEASE-NOTES.md" ] || { echo "Missing releases/v$version/RELEASE-NOTES.md" >&2; exit 1; }
grep -q "^## $version " CHANGELOG.md || { echo "CHANGELOG.md has no '## $version' entry" >&2; exit 1; }
sed -i "s/\"ProductVersion\" \"[0-9.]*\"/\"ProductVersion\" \"$version\"/; s/\"DisplayVersion\" \"[0-9.]*\"/\"DisplayVersion\" \"$version\"/; s/^VIProductVersion \"[0-9.]*\"/VIProductVersion \"$full.0\"/; s/\"FileVersion\" \"[0-9.]*\"/\"FileVersion\" \"$full.0\"/" packaging/windows/installer.nsi
mkdir -p "$assets" build/linux-release
echo "== Slamtilt Reborn $version"

echo "== Linux x86_64"
rm -rf "build/linux-release/releases/$linux"
docker run --rm -v "$PWD:/workspace:ro" -v "$PWD/build/linux-release:/output" \
  -e SLAM_REBORN_NAME="$linux" slamtilt-mean-toolchain:bookworm \
  sh -c "sh /workspace/packaging/reborn-compat-build.sh; rc=\$?; chown -R $uid /output; exit \$rc"
python3 packaging/linux/build-appimage.py --runtime "build/linux-release/releases/$linux" \
  --output build/linux-release/Slamtilt-Reborn-linux-x86_64.AppImage

echo "== Windows x86_64"
# Build and verify share one container: libxmp.dll is installed into its /opt.
# Wine refuses a prefix owned by another user, so the check uses one inside the container.
rm -rf "$windows_out"
docker run --rm -w /workspace -v "$PWD:/workspace" -e SLAM_WINDOWS_OUTPUT="$windows_out" \
  slamtilt-windows-toolchain:bookworm sh -c "sh packaging/windows/build.sh && \
  sed 's|^export WINEPREFIX=.*|export WINEPREFIX=/tmp/wineprefix|' packaging/windows/verify.sh | sh; \
  rc=\$?; chown -R $uid build/windows-release; exit \$rc"

echo "== Linux ARM64 preview"
docker run --rm -v "$PWD:/workspace" slamtilt-arm64-toolchain:bookworm \
  sh -c "/workspace/packaging/arm64/build.sh; rc=\$?; chown -R $uid /workspace/build/arm64-release; exit \$rc"

echo "== Browser"
sh packaging/web/build.sh
python3 packaging/web/finalize.py build/web-release/native/Slamtilt-Reborn.html "$assets/Slamtilt-Reborn.html"

echo "== Assets"
cp build/linux-release/Slamtilt-Reborn-linux-x86_64.AppImage "$assets/"
tar -C build/linux-release/releases -cJf "$assets/Slamtilt-Reborn-linux-x86_64.tar.xz" "$linux"
cp "$windows_out/Slamtilt-Reborn-windows-x86_64-portable.zip" "$windows_out/Slamtilt-Reborn-windows-x86_64-setup.exe" "$assets/"
cp build/arm64-release/slamtilt-reborn-linux-aarch64.tar.gz "$assets/Slamtilt-Reborn-linux-arm64-preview.tar.gz"

# No original game data may enter a package.
leak=$( { tar tJf "$assets/Slamtilt-Reborn-linux-x86_64.tar.xz"; tar tzf "$assets/Slamtilt-Reborn-linux-arm64-preview.tar.gz"; \
  unzip -Z1 "$assets/Slamtilt-Reborn-windows-x86_64-portable.zip"; } | grep -E '\.([Dd][Aa][Tt]|[Aa][Dd][Ff]|[Dd][Mm][Ss]|[Ii][Ss][Oo]|[Ll][Hh][Aa])$|SLAMTILT\.EXE$' || true)
[ -z "$leak" ] || { echo "Original data in package:" >&2; echo "$leak" >&2; exit 1; }

(cd "$assets" && sha256sum Slamtilt-Reborn.html Slamtilt-Reborn-linux-arm64-preview.tar.gz \
  Slamtilt-Reborn-linux-x86_64.AppImage Slamtilt-Reborn-linux-x86_64.tar.xz \
  Slamtilt-Reborn-windows-x86_64-portable.zip Slamtilt-Reborn-windows-x86_64-setup.exe > SHA256SUMS)
cp "$assets/SHA256SUMS" "releases/v$version/SHA256SUMS"
ls -l "$assets"

if [ $publish = 1 ]; then
  [ -z "$(git status --porcelain -- releases CMakeLists.txt CHANGELOG.md packaging)" ] || \
    { echo "Commit releases/v$version and version changes before publishing" >&2; exit 1; }
  git tag -a "v$version" -m "Slamtilt Reborn $version"
  git push origin "v$version"
  gh release create "v$version" --title "Slamtilt Reborn $version" \
    --notes-file "releases/v$version/RELEASE-NOTES.md" "$assets"/*
fi
echo "== Done: $assets"
