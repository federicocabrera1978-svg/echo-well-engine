# Seguridad

## Fuzzing + sanitizers (CI)

Superficie de entrada no confiable: archivos `.ewmap` (`MapLoader`) y fuentes YAML de mapa (`yaml_lite` en `ewmapc`).

- `tests/fuzz/fuzz_map_loader.cpp` — carga bytes arbitrarios y, si validan, recorre secciones, entidades/strings, links, agua, cuerdas, plataformas móviles y capas de chunks.
- `tests/fuzz/fuzz_yaml_lite.cpp` — parsea texto arbitrario.
- Corpus semilla: `tests/fuzz/corpus/{ewmap,yaml}` (incluye `hello` con y sin CRC).

Jobs de CI (`.github/workflows/ci.yml`):

| Job | Qué hace |
|---|---|
| `sanitizers` | GCC, `-DEW_SANITIZE=ON` (ASan + UBSan, sin recover). Corre todo `ctest`, incluidos `fuzz_*_smoke` (20 000 mutaciones deterministas con el driver standalone). |
| `fuzz` | clang + libFuzzer + ASan/UBSan, 60 s por target. Si falla, sube `crash-*` como artifact. |

Local:

```sh
# GCC/clang, driver standalone
cmake -S . -B build-asan -DEW_BUILD_ENGINE=OFF -DEW_SANITIZE=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-asan -j && ctest --test-dir build-asan --output-on-failure
# libFuzzer (clang)
cmake -S . -B build-fuzz -DEW_BUILD_ENGINE=OFF -DEW_SANITIZE=ON -DEW_LIBFUZZER=ON -DCMAKE_CXX_COMPILER=clang++
cmake --build build-fuzz -j --target fuzz_map_loader
./build-fuzz/fuzz_map_loader -max_total_time=300 tests/fuzz/corpus/ewmap
```

Para reproducir un crash: `./build-fuzz/fuzz_map_loader crash-<hash>`.

## Seguridad del repositorio en GitHub (activado el 2026-12-05)

| Control | Estado | Cómo se activó / dónde |
|---|---|---|
| Dependabot alerts (vulnerabilidades) | activo | `PUT /repos/{owner}/{repo}/vulnerability-alerts` |
| Dependabot security updates | activo | `PUT /repos/{owner}/{repo}/automated-security-fixes` |
| Dependabot version updates (GitHub Actions) | activo | `.github/dependabot.yml`: semanal (lunes 09:00 ART), un PR agrupado. Las actions están fijadas por SHA con comentario de versión (`# v4`); Dependabot propone el SHA nuevo |
| Secret scanning | activo | `security_and_analysis.secret_scanning` (repo público) |
| Push protection | activo | `security_and_analysis.secret_scanning_push_protection`: bloquea el push si detecta un secreto conocido |
| CodeQL (C/C++) | activo | `.github/workflows/codeql.yml`: build manual con cmake (motor + tests + fuzzers standalone), suite `security-and-quality`, en push a `main`, en PRs y semanal. Permisos mínimos y actions fijadas por SHA. Resultados en **Security → Code scanning** |
| Fuzzing | activo | ver arriba (`fuzz` en CI: `.ewmap`, YAML, PNG y `save.ewsv`) |

Verificar el estado:

```sh
gh api repos/OWNER/REPO --jq .security_and_analysis
gh api repos/OWNER/REPO/vulnerability-alerts -i | head -1      # 204 = activo
gh api repos/OWNER/REPO/automated-security-fixes               # {"enabled":true,...}
```

Los `.env*` están en `.gitignore` y los workflows usan `permissions: contents: read` por defecto.

## Branch protection (manual, pendiente)

No está activada: requiere permisos de admin del repo (el token de los bots no los tiene). Recomendado en **Settings → Branches → Add rule** para `main`:

- Require a pull request before merging.
- Require status checks to pass: `build`, `sanitizers`, `fuzz`, `engine`.
- Require branches to be up to date before merging.
- Block force pushes y deletions.

Equivalente por API (con token admin): `PUT /repos/{owner}/{repo}/branches/main/protection`.
