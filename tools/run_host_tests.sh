#!/usr/bin/env sh
# Run every host suite even when one fails, and summarize the exact result.
set -u

HOST_CC=${HOST_CC:-}
if [ -z "$HOST_CC" ]; then
  for candidate in gcc clang cc; do
    if command -v "$candidate" >/dev/null 2>&1; then HOST_CC=$candidate; break; fi
  done
fi
if [ -z "$HOST_CC" ]; then
  echo "No host C compiler found (tried gcc, clang, cc)."
  echo "Install GCC/Clang (e.g. MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc),"
  echo "open a shell where it is on PATH, then run: make test"
  exit 0
fi

TMP_DIR=$(mktemp -d "${TMPDIR:-/tmp}/nt3ds-test.XXXXXX") || exit 1
trap 'rm -rf "$TMP_DIR"' EXIT HUP INT TERM
BASE_FLAGS="-std=c99 -Wall -Wextra -Werror -pedantic -O1 -g"
SAN_FLAGS=""
printf 'Host compiler: %s\n' "$HOST_CC"
printf 'int main(void){return 0;}\n' > "$TMP_DIR/probe.c"
if "$HOST_CC" $BASE_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer \
    "$TMP_DIR/probe.c" -o "$TMP_DIR/probe" >/dev/null 2>&1 &&
    "$TMP_DIR/probe" >/dev/null 2>&1; then
  SAN_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
  echo "Sanitizers: AddressSanitizer + UBSan"
elif "$HOST_CC" $BASE_FLAGS -fsanitize=undefined \
    "$TMP_DIR/probe.c" -o "$TMP_DIR/probe" >/dev/null 2>&1 &&
    "$TMP_DIR/probe" >/dev/null 2>&1; then
  SAN_FLAGS="-fsanitize=undefined"
  echo "Sanitizers: UBSan only (AddressSanitizer unavailable)"
else
  echo "Sanitizers unavailable; running tests without sanitizers."
fi

TOTAL=0
PASSED=0
FAILED=0
compile_run() {
  name=$1
  shift
  TOTAL=$((TOTAL + 1))
  printf '[test] %s ... ' "$name"
  # Compiler and sanitizer options are intentionally word-split.
  # shellcheck disable=SC2086
  if "$HOST_CC" $BASE_FLAGS $SAN_FLAGS -Iinclude -Idata -Isource/platform \
      "$@" -lm -o "$TMP_DIR/$name" >"$TMP_DIR/$name.build.log" 2>&1; then
    if "$TMP_DIR/$name" >"$TMP_DIR/$name.run.log" 2>&1; then
      echo PASS
      if [ "$name" = smoke_test ]; then cat "$TMP_DIR/$name.run.log"; fi
      PASSED=$((PASSED + 1))
    else
      echo FAIL
      cat "$TMP_DIR/$name.run.log"
      FAILED=$((FAILED + 1))
    fi
  else
    echo FAIL
    cat "$TMP_DIR/$name.build.log"
    FAILED=$((FAILED + 1))
  fi
}

compile_run test_pool source/nt_pool.c tests/test_pool.c
compile_run test_input source/nt_input.c tests/test_input.c
compile_run test_language source/platform/language.c tests/test_language.c
compile_run test_hud source/platform/language.c source/nt_hud.c tests/test_hud.c
compile_run test_entity source/nt_entity.c tests/test_entity.c
compile_run test_levelgen source/nt_levelgen.c source/nt_area_params.c tests/test_levelgen.c
compile_run test_gameplay source/nt_gameplay.c source/nt_entity.c source/nt_pool.c \
  data/nt_weapon_data.c data/nt_enemy_data.c data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_gameplay.c
compile_run smoke_test source/nt_gameplay.c source/nt_entity.c source/nt_pool.c \
  source/nt_levelgen.c source/nt_area_params.c source/nt_input.c source/nt_hud.c \
  source/platform/language.c data/nt_weapon_data.c data/nt_enemy_data.c data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c \
  tests/smoke_test.c
compile_run test_world_collision source/nt_gameplay.c source/nt_entity.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  data/nt_weapon_data.c data/nt_enemy_data.c data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_world_collision.c
compile_run test_population source/nt_gameplay.c source/nt_entity.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  data/nt_weapon_data.c data/nt_enemy_data.c data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_population.c
compile_run test_world_tiles source/nt_world_tiles.c source/nt_levelgen.c \
  source/nt_area_params.c tests/test_world_tiles.c
compile_run test_world_props source/nt_world_props.c source/nt_world_tiles.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  source/nt_area_atlases.c source/nt_gameplay.c source/nt_entity.c \
  data/nt_prop_data.c data/nt_weapon_data.c data/nt_enemy_data.c \
  data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_world_props.c
compile_run test_world_review source/nt_world_props.c source/nt_world_tiles.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  source/nt_area_atlases.c source/nt_gameplay.c source/nt_entity.c \
  data/nt_prop_data.c data/nt_weapon_data.c data/nt_enemy_data.c \
  data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_world_review.c
compile_run test_portals source/nt_world_props.c source/nt_world_tiles.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  source/nt_area_atlases.c source/nt_gameplay.c source/nt_entity.c \
  data/nt_prop_data.c data/nt_weapon_data.c data/nt_enemy_data.c \
  data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_portals.c
compile_run test_arsenal source/nt_world_props.c source/nt_world_tiles.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  source/nt_area_atlases.c source/nt_gameplay.c source/nt_entity.c \
  data/nt_prop_data.c data/nt_weapon_data.c data/nt_enemy_data.c \
  data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_arsenal.c
compile_run test_mutations source/nt_world_props.c source/nt_world_tiles.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  source/nt_area_atlases.c source/nt_gameplay.c source/nt_entity.c \
  data/nt_prop_data.c data/nt_weapon_data.c data/nt_enemy_data.c \
  data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_mutations.c
compile_run test_characters source/nt_world_props.c source/nt_world_tiles.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  source/nt_area_atlases.c source/nt_gameplay.c source/nt_entity.c source/nt_input.c \
  data/nt_prop_data.c data/nt_weapon_data.c data/nt_enemy_data.c \
  data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_characters.c
compile_run test_autoaim source/nt_world_props.c source/nt_world_tiles.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  source/nt_area_atlases.c source/nt_gameplay.c source/nt_entity.c \
  data/nt_prop_data.c data/nt_weapon_data.c data/nt_enemy_data.c \
  data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_autoaim.c
compile_run test_bosses source/nt_world_props.c source/nt_world_tiles.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  source/nt_area_atlases.c source/nt_gameplay.c source/nt_entity.c \
  data/nt_prop_data.c data/nt_weapon_data.c data/nt_enemy_data.c \
  data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_bosses.c
compile_run test_secrets source/nt_world_props.c source/nt_world_tiles.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  source/nt_area_atlases.c source/nt_gameplay.c source/nt_entity.c \
  data/nt_prop_data.c data/nt_weapon_data.c data/nt_enemy_data.c \
  data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_secrets.c
compile_run test_prioridad_a source/nt_world_props.c source/nt_world_tiles.c \
  source/nt_pool.c source/nt_levelgen.c source/nt_area_params.c \
  source/nt_area_atlases.c source/nt_gameplay.c source/nt_entity.c \
  data/nt_prop_data.c data/nt_weapon_data.c data/nt_enemy_data.c \
  data/nt_chest_data.c data/nt_character_data.c data/nt_portal_data.c data/nt_mutation_data.c data/nt_ultra_data.c data/nt_boss_data.c data/nt_secret_data.c data/nt_crown_data.c tests/test_prioridad_a.c

printf '%s de %s suites PASS; %s FAIL.\n' "$PASSED" "$TOTAL" "$FAILED"
[ "$FAILED" -eq 0 ]
