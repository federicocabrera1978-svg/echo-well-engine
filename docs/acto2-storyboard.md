# Storyboard — Acto II: *Las Cenizas de la Vigía*

Continuación directa del **Acto I (*El Calabozo del Wyrm*)**. En el Acto I descendimos al subsuelo como una silueta pequeña en un metroidvania cerrado, rompimos los Tres Sellos Elementales (Piedra, Sombra y Agua), vencimos a Pepe en el Campanario, liberamos al Wyrm y encendimos el Nido Primordial, haciendo volar a las 8 crías jóvenes hacia la superficie congelada.

---

## 1. Premisa y eje central

La **Orden de la Vigía** sigue en pie en la superficie. Al ver salir a las crías del Pozo, los Maestres de la Vigía lanzan redes de hielo y sellan las torres del cielo para volver a capturarlas.

- **Misión:** subir desde la boca del Pozo hacia la superficie helada, rescatar a las crías dispersas, cruzar las defensas de la Orden y destruir el **Relicario del Sol / Invierno** en la cumbre de la Ciudadela.
- **Aliados:** el **Wyrm liberado** (todavía débil, abre pasos y da pistas) y el **Centinela Disidente** de la Guarida.
- **Doble ascenso:** a medida que el héroe sube hacia la luz, **crece su presencia visual** y **muta el concepto de juego** episodio a episodio (dejando atrás el metroidvania cerrado del inframundo).

---

## 2. Presencia visual evolutiva (`hero_presence`)

El motor escala progresivamente al protagonista (Sr. del Farol, La Zarigüeya, El Castor), su aura y el radio de su farol según el nivel del episodio (`engine/game/campaign.hpp`, `frame_view.hpp`, `gbuffer_map.frag`):

| Nivel | Episodios | Escala | Farol | Aura en `gbuffer_map.frag` | Significado |
| :---: | :--- | :---: | :---: | :--- | :--- |
| **0** | `world`, `slice`, `level2`, `level3` | `1.00×` | `1.00×` | Sin aura *(render Acto I intacto)* | Silueta del inframundo |
| **1** | `ep1`, `ep2` | `1.15×` | `1.12×` | Contorno frío-cálido sutil | Salida del inframundo |
| **2** | `ep3`, `ep4`, `ep5` | `1.25×` | `1.25×` | Aura de Llama Viva naranja-dorada pulsante | Despertar de la Llama |
| **3** | `ep6`, `ep7`, `ep8` | `1.38×` | `1.40×` | Aura solar dorada intensa | Héroe Ascendido |

---

## 3. Los 8 Episodios (`ep1` → `ep8`)

| Ep. | Mapa y Título HUD | Bioma | Mutación del concepto | Puzzle / Desafío central | Jefe / Sub-boss | Historia (Inicio → Cierre) |
| :---: | :--- | :--- | :--- | :--- | :--- | :--- |
| **1** | `ep1` — `EP 1: LA BOCA DEL POZO` | Ruinas nevadas, amanecer frío | **Plataformas lineal de escape** *(sin backtracking)* | Compuertas congeladas que abren al activar braseros / palancas en secuencia sin caer al hielo. | **Guardia del Umbral** *(coloso de escarcha con carga corta)* | Salís del Pozo tras las crías; el Wyrm te marca el rumbo hacia el bosque helado. |
| **2** | `ep2` — `EP 2: BOSQUE DE ESCARCHA` | Árboles cristalizados y viento fuerte | **Física y pendientes con ventisca** *(el viento empuja saltos)* | Brisa + plataformas móviles + cristales rompibles con Dash entre copas. | **Pepe de la Ventisca** *(revancha en ladera helada empinada)* | Rastreás las huellas de las crías entre la nieve y superás la emboscada de Pepe. |
| **3** | `ep3` — `EP 3: ACUEDUCTOS HELADOS` | Compuertas de hielo y vapor | **Puzzle lógico puro por sala** *(agua, gravedad y compuertas)* | `flood_switch` + switches temporizados para subir agua tibia y cruzar techos invertidos. | **Sifón de Bronce** *(máquina hidráulica de chorros y saltos)* | Reactivás las calderas con ayuda del Cronista para derretir el valle. |
| **4** | `ep4` — `EP 4: LA FORJA APAGADA` | Hornos muertos y ceniza | **Acción / Arena por oleadas** *(combate intenso)* | `reveal_block` + muros rompibles + palancas dobles que invierten puertas. | **Maestro Forjador** *(ondas de suelo y brasas en arco)* | Rescatás a la primera cría capturada y despertás tu *Presencia Nivel 2*. |
| **5** | `ep5` — `EP 5: VIADUCTO DE LOS ECOS` | Puentes colgantes sobre el abismo | **Persecución / Contrareloj** *(cuerdas y switches temporizados)* | Cuerdas largas, muros para trepar y puertas temporizadas encadenadas. | **Vigía Alado** *(jefe aéreo que baja en picada)* | El Centinela Disidente te abre paso antes de caer herido y te da la llave alta. |
| **6** | `ep6` — `EP 6: CLAUSTROS DE LA ORDEN` | Biblioteca y vitrales rotos | **Táctico / Misterio con Farol** *(observación y pistas)* | Leer estelas para accionar palancas en orden y revelar caminos ocultos. | **Inquisidor de Sombra** *(teletransporte y abanicos)* | Descubrís que la Orden temía una vieja profecía de ceniza; alcanzás *Presencia Nivel 3*. |
| **7** | `ep7` — `EP 7: AGUJA DEL INVIERNO` | Torre vertical de cristal y tormenta | **Escalada arcade vertical** *(tower-climber)* | Trepar + Dash II + bloques espectrales + switches temporizados en vertical. | **Los Gemelos del Sello** *(dos guardianes coordinados)* | Ascenso frenético mientras el Wyrm distrae a las defensas exteriores. |
| **8** | `ep8` — `EP 8: RELICARIO DEL SOL` | Cumbre sobre las nubes | **Clímax cinemático / Boss multi-fase** *(cielo abierto)* | Último puzzle simbólico de los 3 elementos (Piedra, Sombra, Agua) ante el trono. | **Arconte de la Vigía** *(2 fases: armadura de hielo → núcleo solar)* | Rompés el Relicario; el Wyrm y las crías devuelven el sol al mundo. |
