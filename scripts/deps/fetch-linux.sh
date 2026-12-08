#!/usr/bin/env bash
set -euo pipefail

deps_dir="$1"
mkdir -p -- "$deps_dir"

fetch_revision() {
    local name="$1" remote="$2" revision="$3"
    local checkout="$deps_dir/$name"
    if [[ -d "$checkout/.git" ]]; then
        if [[ "$(git -C "$checkout" rev-parse HEAD)" != "$revision" ]]; then
            printf 'Revisión inesperada en %s. Usa un directorio de dependencias vacío.\n' "$checkout" >&2
            exit 1
        fi
        return
    fi

    local stage
    stage="$(mktemp -d "$deps_dir/.$name.XXXXXXXX")"
    git -C "$stage" init --quiet
    git -C "$stage" remote add origin "$remote"
    git -C "$stage" fetch --quiet --depth 1 origin "$revision"
    git -C "$stage" checkout --quiet --detach FETCH_HEAD
    test "$(git -C "$stage" rev-parse HEAD)" = "$revision"
    mv -T -- "$stage" "$checkout"
}

fetch_revision sourcemod-1.12 https://github.com/alliedmodders/sourcemod.git 3f7460671f7adc4a3c6791a47d21ba3e7b5fba91
git -C "$deps_dir/sourcemod-1.12" submodule update --init --depth 1 -- public/amtl public/safetyhook sourcepawn
fetch_revision mmsource-1.12 https://github.com/alliedmodders/metamod-source.git 1ef6f24512801c24998a8b2939428f8ce44ad341
fetch_revision hl2sdk-l4d2 https://github.com/alliedmodders/hl2sdk.git ee978cde412bb8720453f1f89e5748ec1449a4b3
