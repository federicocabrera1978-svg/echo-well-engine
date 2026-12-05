# Seguridad

## Fuzzing + sanitizers (CI)

Superficie de entrada no confiable: archivos `.ewmap` (`MapLoader`), fuentes YAML de mapa (`yaml_lite` en `ewmapc`), atlas PNG y partidas guardadas (`save.ewsv`, `decode_save`).

- `tests/fuzz/fuzz_map_loader.cpp` — carga bytes arbitrarios y, si validan, recorre secciones, entidades/strings, links, agua, cuerdas, plataformas móviles y capas de chunks.
- `tests/fuzz/fuzz_yaml_lite.cpp` — parsea texto arbitrario.
- `tests/fuzz/fuzz_atlas.cpp` — decodifica PNG arbitrarios del atlas.
- `tests/fuzz/fuzz_save.cpp` — `decode_save` con bytes arbitrarios. Si acepta el input: un save de la versión vigente tiene que re-codificar a los mismos bytes (formato canónico) y cualquier versión v1..v5 tiene que re-codificar como vigente, volver a decodificar y ser punto fijo.
- Corpus semilla: `tests/fuzz/corpus/{ewmap,yaml,png,save}` (incluye `hello` con y sin CRC). El corpus de saves cubre v1..v5 (`gen_v*.ewsv`, generado con `python3 tools/gen_save_corpus.py`); el test `save_corpus` falla si algún seed deja de ser válido o si falta una versión (por ejemplo al subir `kSaveVersion`: regenerar el corpus).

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
| CodeQL (C/C++) | activo | `.github/workflows/codeql.yml`: build manual con cmake (motor + tests + fuzzers standalone), suite `security-extended` (config en `.github/codeql/codeql-config.yml`), en push a `main`, en PRs y semanal; el SARIF se filtra con `.github/scripts/filter_sarif.py` para descartar terceros (`build/`, `third_party/`) y `tests/`, porque `paths-ignore` no se aplica a C/C++ con build manual. Permisos mínimos y actions fijadas por SHA. Resultados en **Security → Code scanning** |
| Fuzzing | activo | ver arriba (`fuzz` en CI: `.ewmap`, YAML, PNG y `save.ewsv`) |

Verificar el estado:

```sh
gh api repos/OWNER/REPO --jq .security_and_analysis
gh api repos/OWNER/REPO/vulnerability-alerts -i | head -1      # 204 = activo
gh api repos/OWNER/REPO/automated-security-fixes               # {"enabled":true,...}
```

Los `.env*` están en `.gitignore` y los workflows usan `permissions: contents: read` por defecto.

## Branch protection (manual, pendiente: la hace el dueño del repo)

No está activada; la decide y la aplica Federico desde GitHub. Pasos (Settings → Rules → Rulesets, o el clásico Settings → Branches):

1. Repo → **Settings** → **Branches** → **Add branch ruleset** (o *Add classic branch protection rule*) con branch name pattern `main`.
2. Activar **Require a pull request before merging** (aprobaciones requeridas: 0, porque el repo tiene un solo dueño; se puede subir a 1 si se suma otra persona).
3. Activar **Require status checks to pass before merging** y **Require branches to be up to date before merging**. Agregar estos checks (se buscan por nombre exacto, aparecen tras correr una vez en un PR):
   `build`, `sanitizers`, `fuzz`, `engine`, `package-linux`, `package-windows`, `Analyze (c-cpp)`.
4. Dejar activos **Block force pushes** y **Restrict deletions** (en el clásico: *Do not allow force pushes* y *Do not allow deletions*).
5. Opcional: **Require conversation resolution**, y *Do not allow bypassing the above settings* (si no, el admin puede mergear salteando los checks, que es lo que pasó con los PR #63 y #66).
6. **Create / Save changes**.

Equivalente por API (con token admin): `PUT /repos/{owner}/{repo}/branches/main/protection`.
