# Pasos para publicar Echo Well en itch.io (los hace Federico)

El kit está **listo y sin publicar**. No se creó ninguna cuenta ni página. Tiempo estimado: 30–40 minutos.

## 0. Antes de empezar
- Release con los zips: https://github.com/federicocabrera1978-svg/echo-well-engine/releases/tag/v0.2.0
  (bajá `echo-well-windows-x86_64.zip` y `echo-well-linux-x86_64.zip`; las sumas SHA-256 están en las notas de la release).
- Textos y datos de cada campo: [PAGINA.md](PAGINA.md). Imágenes: [assets/](assets/).
- Recomendación: hacé una partida corta en Windows con el `.exe` antes de publicar (el QA automático no reemplaza jugarlo).

## 1. Crear la cuenta (la creás vos)
1. Entrá a https://itch.io/register y registrate (email + usuario; el usuario queda en la URL `usuario.itch.io`).
2. Confirmá el email.
3. Activá la verificación en dos pasos en *Settings → Security* (recomendado).

## 2. Cobros ("pagá lo que quieras")
Hacelo antes de poner el precio, o itch.io solo te deja "No payments".
1. *Dashboard → Edit profile → Payments* (o https://itch.io/user/settings/seller).
2. Elegí **PayPal** (alcanza con el email de tu cuenta) o **Stripe**. Si alguno no está disponible para Argentina, usá el otro
   o una cuenta Wise/PayPal. Esto es dinero y datos fiscales: lo cargás vos.

## 3. Crear el proyecto
1. *Dashboard → Create new project* (https://itch.io/game/new).
2. Completá con [PAGINA.md](PAGINA.md): **Title** `Echo Well`; **Project URL** `echo-well`; **Short description**; **Classification** Games;
   **Kind of project** Downloadable; **Release status** In development; **Genre** Platformer; **Tags** (hasta 10).
3. **Pricing:** *$0 or donate* → *Suggested donation* `3` (el mínimo queda en 0).
4. **Description:** pegá la descripción larga en español (y, debajo de una línea `---`, la de inglés si querés las dos).
5. **Uploads:** *Upload files* → subí los dos zips. Tildá *Windows* para el zip de Windows y *Linux* para el de Linux. No tildes "Executable" ni nada más.
6. **Images:** cover `assets/cover.png`; screenshots `assets/screenshot_1..6.png` y `assets/gameplay.gif`.
7. *Edit theme* (opcional): subí `assets/banner.png` como banner.
8. **Visibility & access:** dejalo en **Draft** (borrador) hasta revisar todo; recién después *Public*.
9. **Save & view page**, revisá cómo queda y probá la descarga desde la página en modo borrador.

## 4. Subir con butler (opcional, para las próximas versiones)
butler sube solo lo que cambió (parches chicos) y deja la versión etiquetada.
1. Bajá butler: https://itchio.itch.io/butler (o `curl -L -o butler.zip https://broth.itch.zone/butler/linux-amd64/LATEST/archive/default`; en Windows, `butler-windows-amd64`).
2. `butler login` (abre el navegador para autorizar; guarda la clave en tu máquina, no la compartas).
3. Subí cada zip a su canal:
   ```sh
   butler push echo-well-windows-x86_64.zip TU-USUARIO/echo-well:windows --userversion 0.2.0
   butler push echo-well-linux-x86_64.zip   TU-USUARIO/echo-well:linux   --userversion 0.2.0
   ```
   Los nombres de canal que contienen `windows` y `linux` se marcan solos con esas plataformas.
4. `butler status TU-USUARIO/echo-well` para verificar.

## 5. Publicar
1. Revisá la lista de itch.io *Before you publish* (en la página del proyecto, "Edit game").
2. Pasá la visibilidad a **Public**. Después pegá el link en el README del repo si querés (cambio chico, por PR).

## 6. Después
- Ko-fi (https://ko-fi.com/federicocabrera) ya está en la descripción.
- Cada versión nueva: release en GitHub → `butler push` (paso 4).
- Si querés regenerar capturas y GIF con otra versión: `python3 tools/itch_kit.py CARPETA_BUILD salida/ --font RUTA.ttf` (necesita `xvfb`, `ffmpeg` y Pillow).

## Lo que **no** se hizo (a propósito)
Crear la cuenta de itch.io, configurar cobros, subir archivos y publicar. LICENSE y visibilidad del repo tampoco se tocaron.
