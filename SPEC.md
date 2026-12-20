# UltimateTracker — Especificación

App de escritorio minimalista para gamificar el estudio: cuenta horas por tema, reemplaza la hoja de pomodoros en la pared y el cronómetro online.

## Stack
- C++20 + Qt 6 (Widgets, Sql, Multimedia) + SQLite + CMake.
- Objetivo principal: Windows 11. Portable a Linux/macOS (y Android a futuro).
- Sin navegador embebido. Estética gris oscura, minimalista (tipo app de Claude / Spotify).

## Actividades
- Árbol de actividades de profundidad libre, creadas y nombradas por el usuario (ej. Facultad › Sistemas Operativos › Unidad 3).
- Cada actividad acumula sus horas + las de todas sus subactividades.
- Cada pomodoro pertenece a una actividad (cualquier nivel).
- El contador de 10.000 h existe para cada actividad.
- Gestor: doble click para renombrar, arrastrar para ordenar o anidar, click derecho para agregar subactividad o eliminar. Eliminar no borra horas: pasan a "Sin actividad".

## Ciclo de un pomodoro
1. Se configura actividad + duración (default 25 min) y se le da **play** manualmente.
2. Se puede **pausar** (cartel grande de PAUSA, sin contador de indebidos) o **terminar el pomodoro** antes de tiempo: se guarda lo que llegó a correr. Menos de 1 minuto no se guarda.
3. Al terminar: suena el sonido de progreso. Pantalla con:
   - Botón principal: **Iniciar recreo** (duración editable, default 10 min).
   - **Saltear recreo**: arranca el siguiente pomodoro al instante, "pegado" al anterior (súper pomodoro).
   - No tomar recreo y no volver es un posible final del día.
4. El recreo tiene timer. Al terminar suena una **alarma fuerte que se repite hasta que el usuario la corta** (para despertar).
5. Después del recreo (o al saltearlo) se muestra el siguiente pomodoro **pre-cargado con la configuración del anterior**; se edita ahí mismo si se quiere y se le da play.

## Reproductor (cronómetro)
- Panel a la derecha de la grilla, ~80 % del alto de la vista día. Inspirado en caseteras/DVD: visor con contador grande, LED, carretes que giran, barra de progreso con transcurrido/total como Spotify.
- Rojo = pomodoro; verde agua = recreo (cada tema de color trae sus propios tonos).
- Ajustar la duración antes de arrancar (cada forma se puede apagar en *Ajustes › Cronómetro*):
  - **Rueda del mouse** sobre el tiempo (sensibilidad configurable).
  - **Click en el tiempo** para escribir los minutos (`45`, `90` o `1:30`; Enter confirma, Esc cancela).
  - Botones **−1 −5 · +5 +1** (los de afuera y los de adentro con paso configurable). Sin ellos queda el − / + clásico (de a 5 arriba de 10, de a 1 abajo).
- La nota de un pomodoro se agrega con click derecho y se ve en el tooltip.
- Adentro está todo lo que avanza, cambia o mueve el tiempo: actividad, duración (− / +), play/pausa, terminar pomodoro, iniciar/saltear recreo, terminar recreo, silenciar.
- La actividad se puede cambiar en cualquier momento:
  - En el primer minuto del pomodoro: se corrige la actividad (fue un error).
  - Después: avisa y el pomodoro queda **en pausa para su actividad** (⏸ en el menú, borde punteado en la grilla). Al volver a esa actividad aparece pausado para seguirlo. Si no se retoma en el día, se cierra solo con el tiempo que llevaba. Sobrevive a cerrar la app.
- Los pomodoros se registran solo hoy: viendo otro día, el reproductor muestra "SOLO HOY" e "Ir a hoy".

## Stats en vivo
- Abajo de la grilla: pomodoros, minutos // horas y un tercer dato.
- Por defecto muestra la actividad actual: lo de **hoy** en esa actividad (tercer dato: qué parte del día fue; el total histórico va chiquito en la cabecera, "en total: 124h"); se puede cambiar a todo el día (tercer dato: cuántas actividades distintas).
- El mismo toggle filtra los cuadraditos de la grilla (y su numeración) en todas las vistas.

## Tiempos
| Contador | Qué suma |
|---|---|
| Estudio | Tiempo efectivo de pomodoros (por actividad). |
| Recreos | Tiempo de recreo dentro de la duración pactada. |
| Recreos indebidos | Tiempo muerto entre medio de la jornada: pausas, esperar para arrancar el recreo o el próximo pomodoro, recreo excedido mientras suena la alarma. Solo cuenta si después se vuelve a estudiar ese día. No se muestra mientras pasa: se ve en el resumen del día y en estadísticas. |
| Horas inactivas | Todo lo demás del día (24 h − lo anterior), incluido el tiempo muerto después del último pomodoro. |

## Jornada (sesión)
- La sesión es el día. **«Me voy»** (debajo del reproductor cuando no corre un pomodoro, en la bandeja, Ctrl+Shift+Q; en el celu, debajo de los botones) la termina antes: guarda lo que llevás y el tiempo hasta que vuelvas no cuenta como recreo indebido.
- **El día de la app empieza a las 4 AM** (configurable de 0 a 6 en *Ajustes › General*): lo que estudies a las 2 AM cuenta para el día anterior.
- Se cierra sola pasado el inicio del día (cuando no hay nada en marcha) o al salir de la app.
- El tiempo muerto queda "pendiente": si volvés a estudiar, era recreo indebido; si no, era el final del día (inactivo).
- **Tarjeta del día** (sobre la misma ventana, una vez por día, la primera vez que la mirás): con el saludo activado, "Buen día, ¿listo para ser productivo?" y una frase; si no, "Así te fue ayer". Trae el día anterior (horas, pomodoros, recreos, indebidos), la racha y los comodines que quedan (avisa si hoy se usa un comodín o se corta), el objetivo de hoy y "Hoy arrancás con <actividad> ▾" para cambiarla ahí. En el celu, una tarjeta igual arriba de Hoy.
- Hasta el primer pomodoro del día, la actividad del reproductor titila suave unos segundos y queda marcada (¿es esto lo que querés hacer hoy?).
- Si la app se cierra o se cae con un pomodoro corriendo, al volver se guarda lo que llegó a correr.
- Si se cruza la medianoche, el pomodoro cuenta para el día en que empezó.

## La grilla
- Un cuadradito por pomodoro, se agregan a medida que se arrancan (no hay cantidad fija).
- Dentro de cada cuadradito: su número del día (1, 2, 3…) y el tiempo que representa (ej. `25m`, `1h05`).
- Los pomodoros arrancados salteando el recreo van pegados al anterior con un puente.
- Estados:
  - **En curso:** se va llenando de gris.
  - **Terminado:** negro (como tachar la hoja), con el tiempo que duró.
  - **Último del día:** **rojo**. Para hoy es provisorio: se pinta rojo mientras no haya nada en marcha.
- Click derecho sobre un cuadradito → **Mover a actividad**, **Nota**, **Corregir duración** (solo terminados) o **Borrar pomodoro**. Uno terminado se borra al toque con **Deshacer** en el aviso; el que está en marcha o en pausa pide confirmación.
- **Agrupar** (*Ajustes › Apariencia*): sin agrupar; por actividad con títulos (cada una en su renglón); o en línea, cada actividad recuadrada con una línea fina de su color.
- **Colores por actividad**: automáticos, elegidos a mano (Actividades → Color) o apagados.
- Al cambiar de vista los cuadraditos entran en cascada con un rebote; uno nuevo "salta" solo.
- **Fantasmas de la meta**: los pomodoros que faltan para la meta del día se ven punteados después de los reales (también en semana y mes). Click en uno abre la meta.
- En semana y mes, el día bajo el mouse se ilumina con "ver día ›" y cursor de mano.
- **Tamaño**: el botón de la barra cicla entre todos iguales, proporcional solo a lo ancho (alto fijo, largo ∝ minutos) y proporcional completo (área ∝ minutos). En Ajustes se pueden desactivar variantes o fijar una y esconder el botón.
- **Resaltar** (*Ajustes › Cuadraditos*): por defecto, el que está corriendo se llena con el color del pomodoro (texto negro encima; con la paleta roja, el resaltado es negro); el rojo del último del día queda como opción.
- **Número**: adentro arriba al centro, afuera arriba (como en los bocetos) u oculto; con "Nº" opcional. Los números de los cuadraditos usan la fuente del cronómetro.
- **Proporcional completo**: lado ∝ √minutos (área ∝ tiempo), en orden y alineados abajo como un gráfico, con el agrupado elegido. El de 25' conserva su tamaño salvo que el más grande no entre.
- **Proporcional a lo ancho**: solo cambia el largo; el tiempo, el número y la marca tienen el mismo tamaño en todos y no se estiran. Los segmentos: 5 por cada 25'.
- **Estilo** (*Ajustes › Cuadraditos*, con muestra en vivo):
  - Forma: Clásico, Inclinado (romboide apoyado sobre su base, esquinas suaves), Tarjeta (vertical), Biselado (dos esquinas cortadas suaves). El número va arriba al centro.
  - Marca de hecho: ninguna, diagonal (finita, del color del número, sin tapar el tiempo), cruz delicada, tilde redondo, tilde cuadrado.
  - Llenado del que corre: barra, líquido (avanza de izquierda a derecha con el frente ondulado), segmentos (vacíos con borde fino, llenos sólidos, el actual se carga de abajo hacia arriba; inclinados en la forma inclinada), reloj.
  - Invertidos (por defecto): fondo gris que se va llenando del color de terminado.
  - Colores propios de los cuadraditos (del tema, naranja, rojo, azul, verde, papel), grosor de borde, tamaño base (60–170 %), rayita de la actividad y nombre de la actividad opcionales.
  - Al completarse: rebote, sellado, destello, volteo (después del festejo grande).
- Vistas tipo Google Calendar:
  - **Día** (al abrir siempre muestra hoy): ventana horizontal chica. Banda gris con la tarea del día (opcional) a la izquierda y la fecha a la derecha (por defecto `26/10/26`; en Ajustes se puede poner escrita).
  - **Semana** (lunes a domingo): la ventana se agranda.
  - **Mes**: la ventana se agranda más. Siempre se ven los cuadraditos.

## Objetivo del día
- La barra de arriba muestra solo lo que escribiste en "¿Qué querés lograr hoy?" (vacía si no escribiste nada); click ahí, el botón de la diana o **G** abren el panel que sale desde la derecha. Para otros días dice "¿Qué querés lograr este día?".
- **El progreso es por tiempo acumulado**: los minutos estudiados ese día van llenando los bloques en orden; el bloque que va a medias se ve lleno en parte (dos pomodoros de 3m no completan dos bloques de 40m). Click derecho en un día de la semana o el mes → "Poner meta…" para planearla.
- La tarea del día (texto) también se edita ahí.
- **Por tiempo** (se escribe directo en el número: `3h30`, `3:30`, `4` o `210`; con el foco, la rueda va de a 15 min; se pasa a pomodoros con la duración que estés usando, redondeando para arriba) o **por pomodoros**: filas "[−] 3 [+] × [−] 30m [+]" con "+ Agregar" (scrollea si hay muchas), o escrito como `3x30 + 2x25` (se elige en Ajustes › General).
- Por pomodoros, el reproductor viene precargado con la duración del próximo bloque del objetivo.
- **Con actividad** (B2): cada fila elige su actividad ("1 de 25 para AM2 + 3 de 30 para SO") o "cualquiera". Se guarda como `1x25@<id>+3x30@<id>`. Los fantasmas toman el color de su actividad y van en su grupo; los bloques con actividad se llenan con lo estudiado en ella (o en sus subactividades) y lo que sobra llena los "cualquiera". El próximo pomodoro viene con la duración y la actividad del próximo bloque.
- **El pomodoro en curso** (*Ajustes › General*): *reemplaza al fantasma* (por defecto: al dar play, el fantasma que le toca se oculta; si lo cortás antes, vuelve con lo que faltó) o *se funde con el fantasma al terminar* (el fantasma se va llenando y al terminar vuela hasta el cuadradito hecho).
- **Repetir** como en Google Calendar: solo ese día, todos los días, de lunes a viernes o días elegidos. Cambiar una meta que se repite corta la anterior el día antes (el pasado no cambia). Quitar: "solo este día" o "desde este día en adelante".
- Progreso en el panel; al cumplirla, festejo con sonido (una vez por día).
- **Con recreos**: debajo del total, "3h20 de estudio · ≈ 4h05 con recreos" (un recreo entre bloque y bloque). *Ajustes › General › Recreos del objetivo*: tu duración de recreo (por defecto) o tu promedio real de las últimas 4 semanas. También en el celu.

## Festejos
- Al terminar un pomodoro, cumplir el objetivo o llegar a un hito, cada uno con su estilo (*Ajustes › Festejos y sonidos*):
  - Visor: anillo tipo visor de cámara, emblema con rebote (dorado para hitos). Click lo cierra.
  - Minimalistas, que no tapan ni bloquean: Línea (trazo fino arriba + texto chico), Borde (el contorno de la ventana se dibuja una vez), Tilde (círculo chico con tilde), Cifra ("+25m" grande y finito que sube y se va).
- Se pueden apagar del todo.

## Sonidos
- *Ajustes › Festejos y sonidos*, con ▶ para escuchar: fin de pomodoro (Arpegio, Suave, Campana, Madera, Digital, ninguno), logro (Obturador y arpegio, Acorde suave, ninguno), alarma del recreo (Despertador, Marimba, Campanitas) y volumen general. Los genera `tools/make_sounds.py`.
- El reproductor sigue a la salida de audio actual de Windows (se rearma si cambia, si falló o si pasó mucho sin sonar, y reintenta si no sonó). Cada sonido o falla queda en `sonidos.log` junto a la base. Al probar uno, Ajustes dice por qué salida suena. Además, una notificación de Windows al terminar el pomodoro o el recreo (se puede apagar).

## Estadísticas
- Por día, semana, mes y año, filtrables por actividad, con los cuatro contadores.
- **Mapa de calor** anual (una celda por día, más intensa cuanto más se estudió).
- **Objetivos** (B2): tarjeta "4 de 6 cumplidos · faltaron 2h30", rayita del objetivo en cada barra y barras verdes los días cumplidos, borde en el mapa de calor, y en el día "objetivo 4h: faltaron 50m".
- **Racha**: cuentan solo los días con algún pomodoro guardado. 1 o 2 comodines por semana (configurable) la sostienen pero no suman días.
- **Colores**: barras y mapa de calor en el color del visor del cronómetro (el rojo suave en Gris); cada actividad con su color en las filas, la línea del día y el menú de actividades.
- **Exportar a CSV** (botón ⤓): lo que estás viendo (período + actividad) o todo el historial. Separador `;`, coma decimal, UTF-8: abre directo en Excel en español.
- Cambiar de período o actividad hace un fundido corto; los períodos vacíos lo dicen ("Sin horas esta semana").

## Hitos
Tres plazos; cada uno se prende, se apaga y se ajusta en *Ajustes › Hitos*.
- **Corto plazo**
  - *Marca del día*: bronce, plata y oro (2 h, 4 h y 6 h por defecto). Tres puntitos al lado de "estudiado" (vista de todo el día).
  - *Rachas*: aviso a los 3, 7, 14, 30, 60, 100, 180 y 365 días. *Récords*: mejor día, mejor semana y racha más larga.
  - *Meta semanal* (20 h por defecto): una línea finita abajo de la grilla que se llena; al cumplirla, aviso.
  - Festejo: el estilo elegido para "objetivo" (minimalista por defecto).
- **Mediano plazo**
  - *Horas por actividad*: 1, 5, 10, 25, 50, 100, 150, 200, 300, 400, 500, 750, 1.000 y después cada 500 h.
  - *Constancia*: 2, 4, 8, 12, 26 y 52 semanas seguidas cumpliendo la meta.
  - *Resumen del mes*: al abrir la app en un mes nuevo, horas, días, comparación con el anterior, lo más estudiado y el mejor día.
- **Largo plazo: etapas hacia las 10.000 h**, por actividad y un nivel global con la suma de todo:
  Novato (0–20 h) · Aprendiz (20–100) · Practicante (100–500) · Competente (500–1.000) · Avanzado (1.000–2.500) · Especialista (2.500–5.000) · Experto (5.000–10.000) · Maestro. Cada etapa con subniveles I, II y III. En Estadísticas, cada actividad muestra su etapa y la barra hasta el próximo subnivel.
- Los que saltan con el mismo pomodoro salen juntos en un solo aviso; el festejo es el del más importante.
- **Horas previas**: en Actividades, click derecho → "Horas previas…" para sumar lo que ya tenías. Cuentan en el total, los hitos y las etapas, no en los días.

## Ventana
- Visible mientras el usuario quiera; opción "siempre visible"; botón de minimizar.
- Redimensionable desde los bordes (se puede desactivar en Ajustes). Cada vista recuerda para siempre el tamaño que le dejaste.
- Click derecho en la barra de arriba → restablecer el tamaño original (de esta vista o de todas).
- Al agrandar la vista (semana, mes, estadísticas) y volver a achicarla, la ventana vuelve al lugar donde estaba.
- Tooltips en todos los botones de la barra.
- **Modo edge**: se esconde contra cualquier borde (incluido el superior) con una animación, dejando solo una pestañita fina, sin timer visible. Con el mouse encima la pestañita sale un poco más.
- Cuando termina un timer, la ventana sale sola y suena. Si estás en pantalla completa (juego, presentación, video) no se mete adelante: avisa en la bandeja (se puede apagar).
- **Tamaño**: chica / mediana (por defecto, +15 %) / grande (+35 %) en *Ajustes › Apariencia*.
- **Pantalla completa**: menú ⋯ o **F11**; **Esc** sale.
- **Barra de arriba** liviana: tamaño de cuadraditos, zoom, objetivo, estadísticas y ⋯ (actividades, ajustes, mini reproductor, siempre visible, esconder en el borde, pantalla completa, salir).
- **Visor del cronómetro**: del color del acento (por defecto, con tinta negra), oscuro siempre o siguiendo al tema.
- **Formato de tiempo** único en toda la app: "25m", "1h40".
- **Temas de color**: color (Gris por defecto, Ultra, Rosa, Rojo, Azul, Mostaza) + modo Oscuro / Claro / Seguir a Windows, con vista previa en vivo. Los claros, estilo MKBHD. Opción de acentos fuertes.
- **Atajos**: Espacio play/pausa · ← → día o período · T hoy · Ctrl −/+ zoom · G objetivo · N nota del último pomodoro · S estadísticas · A actividades · M mini · F11 pantalla completa · Esc volver · Ctrl+, ajustes · Ctrl+Z deshacer · ? (o F1) panel con todos.
- **Deshacer**: borrar o mover pomodoros, borrar actividades (sin pregunta: vuelven con subactividades, colores y pomodoros), guardar o quitar objetivos, corregir duración. El aviso de abajo ofrece "Deshacer" (o Ctrl+Z).
- **Estados vacíos**: un cuadradito punteado y dos líneas que dicen qué pasa y qué hacer (primer uso, hoy en blanco, día que no llegó, día sin pomodoros).
- **Ajustes**: "Restablecer esta sección" vuelve la sección visible a los valores por defecto (se guarda con Guardar).
- **Mini reproductor flotante** (M): ventanita siempre visible con pomodoro, actividad, tiempo, play/pausa, terminar y saltear recreo.

## Sistema
- **Iniciar con Windows** (entrada en `HKCU\…\Run` con `--autostart`). Apagado por defecto para instalaciones nuevas.
- **Saludo** (apagado por defecto): la primera vez que usás la PC en el día —al iniciar con Windows, al despertarla o al desbloquearla—, una vez por día. Con la app abierta lo detecta sola; cerrada, una tarea programada de Windows ("UltimateTracker - saludo") la abre con `--wake` y, si hoy ya saludó, no abre nada: "Buen día, ¿estás listo para ser productivo?" con una frase, la racha, lo de ayer y la meta. "A trabajar" se expande hasta la ventana y abre la meta del día; "Por ahora no" cierra el programa. Para verlo a mano: `UltimateTracker.exe --greeting`.
- **Atajo global Ctrl + Alt + P**: pausar / seguir desde cualquier lado.
- **Modo desarrollador**: trabaja sobre una copia de la base (al prenderlo o apagarlo en Ajustes la app se reinicia sola); botón 🧪 para completar ya, acelerar el tiempo y ver festejos, sonidos y saludo.
- **Copia de seguridad diaria**: `%APPDATA%\UltimateTracker\backups` (o la carpeta que elijas), se guardan las últimas 7.

## Celular (Android, beta)
- App en QML sobre el mismo motor de la PC (`mobile/`), con cuatro pestañas abajo:
  - **Hoy**: el reloj (actividad, duración del pomodoro y del recreo, play/pausa, terminar, recreo o seguir sin recreo), el objetivo del día con su barra y los cuadraditos de hoy, con los fantasmas de lo que falta. Tocar un cuadradito: nota, cambiar la actividad o borrarlo (con deshacer).
  - **Objetivo del día** (tocando la tarjeta): "¿Qué querés lograr hoy?", por pomodoros (grupos "4 × 25m", cada uno de una actividad o de cualquiera) o por tiempo, y repetir (solo hoy, lun a vie, todos los días o días sueltos). Igual que en la PC: el próximo pomodoro viene con la duración y la actividad del bloque que sigue.
  - **Estadísticas**: día, semana, mes y año, con flechas para ir hacia atrás y filtro por actividad (tocar una actividad entra en sus subactividades). Total, pomodoros, promedio, días con estudio, objetivos cumplidos (barras verdes), por actividad, y recreos / recreo indebido / inactivo. En "Día", los cuadraditos con sus notas.
  - **Hitos**: etapas hacia las 10.000 h (global y por actividad), marca del día, racha y comodines, récords, meta semanal y cómo va el mes contra el anterior.
  - **Ajustes**: cuenta, duraciones, "el pomodoro en curso ocupa un bloque del objetivo", inicio del día, comodines, hitos (prender/apagar, meta semanal, bronce/plata/oro) y actividades (nombre, color, horas previas, subactividades, borrar).
- Festejos (objetivo cumplido, marcas, rachas, récords, etapas y horas) como en la PC.
- Con la pantalla apagada: notificación con la cuenta regresiva (servicio en primer plano, así Android no corta la app) y alarma exacta que suena y vibra al terminar el pomodoro o el recreo.
- Se compila sola en GitHub Actions y se publica en Releases como `android-beta` (APK firmado siempre con la misma llave: cada versión se instala arriba de la anterior).

## Ayudas
- **Rueda del mouse**: los números, listas y deslizadores no cambian con la rueda mientras recorrés una página; solo si antes les hiciste click y el cursor está encima.
- **Mover varios cuadraditos**: Ctrl + click elige uno por uno, Shift + click los del medio; click derecho › "Mover los N a actividad" (con deshacer). En el menú de un cuadradito: "Mover los N de <actividad> de ese día a…". En el celu, mantener apretado.
- **Mini tutorial**: la primera vez que se abre y desde ⋯ › *Ver tutorial* (en el celu, Ajustes › *Ver tutorial*).

## Sincronización (PC ↔ celu)
- Supabase (gratis): una tabla `records` con una fila por actividad, pomodoro, recreo, objetivo o título de día, protegida para que cada cuenta vea solo lo suyo (`tools/supabase.sql`).
- Cada aparato guarda todo localmente y funciona sin internet. Unos triggers anotan lo que cambia; al sincronizar se baja lo nuevo (gana el cambio más reciente) y se sube lo anotado. Cada minuto con la app abierta en la PC, cada 30 s en el celu, al terminar un pomodoro y al volver a la app.
- La primera vez, las actividades con el mismo nombre y lugar se unen (no queda la "General" duplicada). Un pomodoro que llega corriendo de otro aparato no se cierra solo.
- Cuenta: ⋯ › *Sincronizar con el celu* en la PC; la nube arriba a la derecha en el celu. Crear cuenta → confirmar el mail → Entrar.

## Mejoras 3.0 (beta 4)
- **Estadísticas**: la marca de hoy se ve entera (chips en filas, letra que se achica, medallas arriba a la derecha). Pasar el mouse sobre cualquier dato muestra el detalle; hacer click abre una ventanita adentro de la app (tiempo, recreos, recreo indebido, inactivo, racha, objetivos, marca, semana, récords, nivel). Los récords muestran el dato, la fecha y la comparación con hoy.
- **Racha**: cambiar los comodines por semana rige desde hoy y no toca el pasado (historial en `jokers_history`). "Reiniciar racha…" en el detalle de la racha (con confirmación y "Deshacer el reinicio"); el récord de la racha más larga se conserva. En el celu: Hitos › *Reiniciar racha*.
- **Seguir sin recreo** extiende el mismo pomodoro (tramos seguidos, `segments`; cuenta por unidades de la duración base) y el recreo salteado queda guardado (hasta 60 min, se pierde al cerrar el día) para tomarlo a mitad del pomodoro.
- **Tipo de actividad** (Estudio, Trabajo, Lectura, Práctica o propio): menú de la actividad › *Tipo*. Las subactividades heredan; cuando hay mezcla se usa "foco". Cambia los verbos y textos en toda la app (PC y celu).
- **Saludo tras suspender**: una vez por día; detecta el despertar por salto de reloj (latido de 10 s), muestra la ventana aunque esté minimizada o anclada y espera si la PC está bloqueada. Registro en `arranque.log` (junto a `sonidos.log`).
- **Distracciones** (Ajustes › Cronómetro › Distracciones; apagado por defecto): con un pomodoro corriendo, si la ventana activa coincide con la lista de palabras (por defecto Instagram y WhatsApp) pasado el tiempo de gracia, pantalla roja "RECREO INDEBIDO" y, si se eligió, pausa. Todo local: solo se mira el título/programa de la ventana activa, nada se guarda ni se envía.

## Mejoras 4.0 (beta 5)
- **Marcar a mano**: click derecho en un cuadradito del día › *Marcar como hecho* (duración a elegir). Cuenta igual que uno cronometrado y lleva la marca "manual" (triangulito en la esquina; `pomodoros.manual`, sincronizado).
- **Pausar el recreo**: botón del reproductor (Espacio en PC, botón izquierdo en el celu). El tiempo en pausa cuenta como recreo indebido; se refleja en el vínculo PC↔celu (`break_paused`).
- **Objetivo en bolsa de minutos**: los fantasmas se reparten por los minutos que faltan; si un pomodoro dura más que su bloque, el siguiente se achica (8×25: el primero de 30 → el segundo pasa a 20).
- **Recreo guardado**: tomar cualquier recreo lo pone en cero (el botón sigue sirviendo por si te arrepentís a mitad de un pomodoro doble).
- **Récord roto**: festejo corto con aviso claro (`Celebration::Kind::Record`).
- **Mapa de calor**: selector de métrica (horas, pomodoros, objetivo, indebido, inactivo), escala por cuartiles, puntito = objetivo cumplido, leyenda, hover y click por día.
- **Gráfico del mes**: letra del día, línea de promedio, hover y click con el detalle del día.
- **Evolución** (nueva pestaña en Estadísticas): horas con media móvil de 7 días + regresión + últimas 4 semanas vs 4 anteriores, recreo indebido, horas inactivas, metas semanales y marcas (historial desde que existe la versión, tabla `weekly_goals`), ánimo del día. Lógica en `core/Insights`.
- **Diario del día**: en el panel Objetivo, nota libre + "¿Cómo te va hoy?" (1–5); también en la tarjeta del día y en el celu (hoja del objetivo). `days.note` / `days.mood`, sincronizados. Esquema v9.
- **Primera apertura del día**: abrir la app a mano ahora muestra la tarjeta enseguida (antes dependía del reloj de 30 s). `arranque.log` registra la línea "inicio (a mano/automático)" con los ms hasta tener la ventana.

## Mejoras 4.1 (beta 6, PC)
- **Anotador**: dentro del panel Objetivo, el botón *Anotador ▸* despliega una aleta pegada al borde derecho de la ventana (crece hacia afuera; si la pantalla no deja lugar, corre la ventana a la izquierda) con una hoja libre por día (lo que querés hacer, cómo salió, lo que sea) con el "¿Cómo te va hoy?" (1–5) abajo. Usa `days.note` / `days.mood` (sincronizados, el celu lo ve). *Ajustes › General › Anotador desplegable* apagado devuelve el diario dentro del panel, como en la beta 5.
- **Ánimo al terminar la sesión**: «Me voy» pregunta cómo te fue si todavía no lo cargaste (se apaga en *Ajustes › General*).
- **Detalle solo con click**: pasar el mouse por Estadísticas ya no muestra textos (queda el resaltado y la manito); el click abre el detalle. En Evolución, el click en una barra o punto muestra su dato. El botón ⓘ (interruptor, se recuerda) vuelve a activar la info al pasar el mouse. Los cuadraditos de la grilla conservan su hover.
- **Vista simple / avanzada** (botón junto a la actividad, arranca en Simple y se recuerda, `stats_advanced`): la simple muestra estudio, recreos, racha, objetivos, meta semanal, marca de hoy y récords, el gráfico (el promedio solo como dato) y las actividades; la avanzada suma la línea de promedio, recreos indebidos, horas inactivas, nivel global, el selector del mapa de calor y la pestaña Evolución.
- **Ajustes ordenados**: grupos con títulos (Tiempos y racha, Objetivo y diario, Inicio, Atajos y avisos, Copia de seguridad…), lo menos usado en grupos plegables (*Avanzado*, *Pasos y sensibilidad*, *Tamaño*) y textos más cortos.

## Mejoras 5.0 (beta 7, PC) — tanda 5.0
- **Avisos**: la info extra del hover apagada ya no dice "(queda el click)"; los avisos simples duran 4 s (los de "Deshacer", 8 s) y se hacen **cola** (máx. 3, sin repetidos): no se pisan entre sí ni tapan un "Deshacer".
- **Foco**: los avisos automáticos (fin de pomodoro/recreo, hito) ya no roban el foco ni dejan pasar teclas sueltas (Espacio/N/M) durante 4 s: corrige el recreo que arrancaba solo, el pedido de nota y el mini reproductor inesperados.
- **Próximo pomodoro** = minutos restantes del próximo cuadradito fantasma (16 → el reloj arranca en 16, no en 25).
- **Marcar a mano** (click derecho en un fantasma): usa los minutos y la actividad de ese cuadradito.
- **Estadísticas**: racha grande arriba; "Foco %" reemplaza al recreo indebido en la cabecera (el detalle del indebido sigue en el día y en Avanzada); bloque de actividades más bajo, scrolleable, con selector "Mostrar ▾" de cuáles se ven (`stats_hidden_acts`).
- **Mes**: en la pestaña Mes se alterna *Calendario | Últimos 30 días*; el valor por defecto se elige en Ajustes (`month_mode`).
- **Barra de arriba**: un solo botón de vista (día/semana/mes); el tamaño de los cuadraditos pasa al menú ⋯ (`size_button` apagado por defecto).
- **Evolución**: cuatro fichas con número grande y variación "↑ 12 % vs 28 días antes" (estudio, pomodoros, indebido, inactivo), tarjetas más bajas y sin bordes, titular en lenguaje natural más grande.
- Pendiente de la tanda: color con significado y menos líneas en el resto de la app. Siguen 5.1 (cantidad de sesiones, rutina) y 5.2 (personalizar paneles).
- **Menú ⋯ más corto**: se sacaron *Hitos* (ahora solo en Ajustes › Hitos) y *Actividades* (tecla A, menú de actividad › administrar, o *Ajustes › General › Abrir actividades…*). *Ajustes* queda al final, debajo de *Ver tutorial* y arriba de *Salir*.
- **Menos líneas**: los campos del panel Objetivo, el anotador, el ánimo y las pastillas de tema pierden el borde (se distinguen por el fondo); el borde aparece solo al editar. Colores: rojo = pomodoro, verde agua = recreo, dorado = hitos (sin cambios de paleta).

## Mejoras 5.1 (beta 8, PC)
- **Cantidad de sesiones**: una sesión va del primer pomodoro hasta «Me voy» o una pausa larga (*Ajustes › General › Una pausa más larga corta la sesión*, 60 min por defecto, `session_gap_min`). Cada «Me voy» queda guardado (`session_ends`, esquema v11, solo local); las sesiones se calculan desde los pomodoros (`insights::sessions`), así que también valen para el historial: cuentan en el día en que empezaron y respetan el filtro por actividad. Se ve en la vista avanzada (tarjeta *Sesiones*, con duración promedio y detalle con las últimas) y como renglón en el detalle de cada día.
- **Rutina** (*Ajustes › Rutina*, tabla `routine_events`, `core/Routine`): actividades por fuera de la app con nombre, categoría (Facultad, Trabajo, Gimnasio, Médico, Traslado, Comida, Otro o la que escribas), hora desde/hasta (cruza la medianoche si «hasta» < «desde»), repetición por días de la semana o un solo día. No avisa nada. Se guarda al instante. Sirve para explicar lo inactivo: el detalle de *Horas inactivas* y el de cada día reparten el tiempo en «Facultad 4 h · Gimnasio 1 h · sin motivo 4 h», sin contar dos veces lo que coincide con un pomodoro o recreo. Solo en la PC por ahora (no se sincroniza con el celu).
- Pendiente: mostrar la rutina como bandas en la vista semana, y pasarla al celu.

## Mejoras 5.2 (beta 9, PC)
- **Personalizar estadísticas**: botón *Personalizar* en la vista avanzada (en la simple no existe). Cuatro paneles: *Resumen*, *Hitos y objetivos*, *Gráfico* y *Actividades*. Cada uno se puede **ocultar/mostrar**, **subir/bajar** y tiene tres tamaños **S / M / L**: Resumen (alto de las tarjetas), Hitos (ancho mínimo → cuántos por fila), Gráfico (alto de las barras), Actividades (3 / 6 / 12 filas antes del scroll). **Restablecer** vuelve al orden y tamaños originales; **Listo** sale del modo edición. Se guarda en `stats_layout` (`id:visible:tamaño`, p. ej. `hero:1:1,chips:1:1,chart:1:1,folders:1:1`). Vale también para la vista simple (lo que ocultes o reordenes sigue igual), pero solo se edita desde la avanzada.
- Los paneles ocultos solo aparecen (apagados, con «Mostrar») mientras editás.

## Mejoras 7.0 (PC)
### 7.0-a (beta 17)
- **Récords y Foco intercambian lugar**: arriba, al lado de Estudio, la tarjeta *Tus récords* (más ancha, tres renglones: «Más horas en un día», «Semana con más horas», «Racha más larga»); el *Foco* pasó a ser una tarjeta de la franja de hitos («75 % del tiempo de sesión»). Los ids de tarjeta (`records`, `focus`) no cambian: lo que tenías oculto sigue oculto.
- **Menú ⋯ por secciones**: Siempre visible · Esconder en el borde · Pantalla completa · Mini reproductor / Tamaño de los cuadraditos · Personalizar estadísticas (solo en Estadísticas) / Libreta · **Exportar ▸** (informe completo, CSV de lo que veo, CSV de todo) · Sincronizar con el celu / Atajos · Ver tutorial / Ajustes · Salir. El botón de exportar salió de Estadísticas.
- **Libreta ampliable**: botón ⤢ en la aleta (⤡ para volver); ampliada mide 680 px de ancho y hasta 640 de alto (`notepad_expanded`, se recuerda).

### 7.0-b (beta 18)
- **Resto al final de la cola**: lo estudiado de más en un pomodoro de duración rara se descuenta del *final* de los bloques pendientes (`goals::remainingBlocks`): 4×25 con un primero de 40 → quedan 25, 25, 10. Con actividades, cada actividad descuenta de sus propios últimos bloques; el próximo pomodoro viene con la duración del primer bloque que queda (lo que muestra el primer fantasma, no lo que faltaba del bloque a medias).
- **Objetivo por pomodoros por defecto**: sin selector «Por tiempo / Por pomodoros» en el panel; *Ajustes › General › Estilo del objetivo* (`goal_style`: `pomodoros` por defecto o `time`) define cómo se carga uno nuevo (un objetivo ya guardado se abre en su propio estilo). Cada fila puede llevar su actividad (3×25 de SO + 3×25 de ADS).
- **Arranque y fin estimado** (solo informativo, hoy): debajo del resumen, «Arrancás ahora (14:32) · terminás ≈ 18:40», con lo que falta y un recreo entre bloque y bloque; se actualiza cada 30 s.
- **Mínimo diario de pomodoros** (`ms_daily_pomos`, Ajustes › Hitos junto a la meta semanal; 0 = sin mínimo): debajo de la meta semanal, «Mín. 4 pom/día · hoy 3/4 · semana 5/7» (hoy todavía no cuenta como incumplido); el detalle de la meta semanal lo explica.

### 7.0-c (beta 19)
- **Recreo indebido = pausas con un pomodoro en curso** (`IntervalKind::Pause`, 4); lo que antes se llamaba «recreo indebido» (demoras entre pomodoros, recreo pasado de tiempo, esperar para arrancar, pausa del recreo) ahora se llama **Tiempo muerto** (`undue`, sin cambios en la base). Dos tarjetas y dos métricas separadas (Estadísticas, mapa de calor, Evolución con tarjetas y fichas propias, informe, CSV). El Foco resta ambos. La pausa cuenta desde que apretás pausa hasta que seguís, aunque después cortes el pomodoro. **El historial anterior no se puede separar**: sus pausas quedaron dentro de «Tiempo muerto». Las tarjetas guardadas reciben «Recreo indebido» una vez (`stats_paused_migrated`).
- **Reiniciar pomodoro** (`SessionController::restartPomodoro`): botón ↺ chiquito en la esquina superior derecha del visor, solo con un pomodoro corriendo o en pausa, con confirmación (Cancelar es lo predeterminado). Descarta lo corrido y arranca de cero con la misma duración y actividad.

### 7.0-c2 (beta 20) · Objetivo de arranque
- Tabla `start_goals(day, minute, folder_id, pomos)` (local, no se sincroniza; `CREATE IF NOT EXISTS`, sin subir el esquema) y módulo `core/StartGoal`: `get/save/remove/between`, `when()` (una hora anterior a la de inicio del día lógico cae en el día de calendario siguiente) y `evaluate()`.
- **Cumplido** = el primer pomodoro del día (con tiempo estudiado, no manual) arrancó hasta `kToleranceMin` = 15 min después de la hora **y** se hicieron al menos N pomodoros (`doneUnits`) de la actividad elegida (con sus subcarpetas) o de cualquiera. «Pendiente» = hoy y todavía puede cumplirse; no cuenta en el porcentaje.
- Se ofrece al tocar **Me voy** (para el día siguiente, si no hay uno cargado y `startgoal_offer`, Ajustes › General, está prendido) y desde ⋯ › *Arranque de mañana…* (hora, actividad, mínimo, Quitar). El saludo muestra el de hoy y cómo salió el de ayer. Estadísticas: tarjeta «Arranque» (`startgoal`, «N de M cumplidos», detalle de 30 días).

### 7.0-e (beta 21) · Uso de apps y segundo plano
- **Uso de apps** (`core/AppUsage`, `ui/AppTracker`, `ui/AppUsageDialog`; tabla `app_usage(day, exe, title, in_pomo, sec)` creada con `IF NOT EXISTS`, **solo local**: no se sincroniza ni entra en el informe). Apagado por defecto (`apptrack_on`, Ajustes › Sistema). Cada 5 s toma la ventana al frente (`GetForegroundWindow` → nombre del programa + título) y suma los segundos; con `GetLastInputInfo`, 3 min sin teclado ni mouse no cuentan (`kIdleSec`); un salto mayor a 15 s entre lecturas (PC dormida) no se acredita. Acumula en memoria y guarda cada 60 s y al salir. Solo corre con la app abierta, aunque esté en segundo plano. Costo: una consulta barata a Windows cada 5 s, sin ningún bucle activo.
- Se separa **con un pomodoro corriendo** (corriendo o en pausa) de **fuera de un pomodoro** (`in_pomo`). ⋯ › *Uso de apps…*: dos tortas (dona) lado a lado, con leyenda (programa, tiempo, %), los 6 más usados y «Otros»; Día / Semana / Mes con flechas; al pasar el mouse por un programa, sus ventanas más usadas. *Ajustes › Sistema › Borrar los datos de uso de apps…* lo vacía.
- Windows no trae un informe equivalente utilizable (la «Línea de tiempo» se sacó; SRUM necesita administrador y no tiene títulos de ventana ni inactividad), por eso se mide acá.
- **Segundo plano**: cerrar la ventana (X, Alt+F4) ahora la manda a la bandeja aunque no haya pomodoro (`close_to_tray`, por defecto prendido, Ajustes › Sistema). Solo ⋯ › *Salir* o el menú de la bandeja cierran de verdad (`m_quitting`); al apagar Windows no se bloquea el cierre.

### 7.0-d (beta 22) · Estadísticas: grilla con imán
- Se sacan los paneles Resumen / Hitos con S-M-L y los botones ▲▼: **todo es una tarjeta en una grilla de 12 columnas** (6 si el ancho es menor a ~520 px; los anchos se guardan en doceavos). Alto de celda 28 px + 4 de separación (beta 26: antes 22 + 10, que dejaba un margen de más entre tarjetas). Tarjetas: `streak, study, records, breaks, undue, paused, inactive, sessions, goals, mark, startgoal, weekly, focus, level`; secciones: `chart` (Gráfico) y `folders` (Actividades), que ahora también se pueden sacar y volver con *＋ Tarjetas* (están en `stats_cards_*`).
- **Acomodo** (`StatsCanvas::flow`): en orden, cada tarjeta va al primer hueco libre sin retroceder detrás de la anterior. Solo entran las que están prendidas y tienen datos hoy. Por defecto: racha 4×3, estudio 3×3, récords 5×3, finas 3×2, hitos 4×2 (meta semanal 4×3), gráfico 12×7 y actividades 12×9. El gráfico de Día y de Año tienen alto propio (solo se estira el ancho); el de barras se ajusta (`plotH` = alto − 64) y la lista de actividades muestra tantas filas como entren, con scroll.
- **Editar** (⋯ › Personalizar estadísticas): arrastrar una tarjeta la mueve (la lista se reordena en vivo según dónde esté el mouse; la página se desplaza sola cerca de los bordes); estirar del borde derecho, el inferior o la esquina cambia columnas/filas con imán (mín. 2×2 en tarjetas, 6×5 el gráfico, 6×4 las actividades). Mientras se mueve o estira se ven los puntos de la grilla y un casillero punteado donde va a quedar. Al soltar, y en cada reacomodo, un **resorte** (`kSpringK` 420, `kSpringC` 28, ~5 % de rebote) lleva cada tarjeta a su lugar: es la señal visual de que se acomodó. Fuera del modo edición no hay animación.
- **Estilo Android (beta 24)**: sin gravedad, cada tarjeta queda exactamente donde la soltás (se permiten huecos, se pueden apilar en hilera o dejar espacios); si se pisan, la de abajo se corre. Se estira desde los **cuatro bordes y las cuatro esquinas** (el mouse cambia a la flecha doble correspondiente y el borde agarrable se ilumina); desde la izquierda o arriba la tarjeta crece hacia ese lado. Ya no se dibujan flechitas. Mínimos: racha y récords 3×3, el resto 2×2.
- **Beta 25**: el cursor de redimensionar ahora salta en todos los bordes (antes la zona de click de cada tarjeta lo tapaba); racha y estudio agrandados centran su contenido (la cifra de estudio también crece); las secciones (gráfico, actividades) suben hasta apoyarse en lo de arriba para que no quede un margen suelto, las tarjetas siguen sin gravedad.
- **Beta 27**: todas las tarjetas (no las secciones) dibujan su contenido a escala: si se agranda más que su tamaño base (racha 240×92, estudio 180×92, récords 310×92, finas 180×60, hitos 240×60/92 px) el texto crece hasta ×3 de lo estirado (beta 28: crece el 45 % de lo que se estira) y el bloque queda centrado (ancho máximo 1,6 × la base). Zonas de click y ✕ se mantienen en tamaño real.
- **Grilla fina (beta 29)**: la grilla pasó de 12 columnas × 32 px a **48 columnas × 8 px**, sin margen entre casilleros ni gravedad en ninguna tarjeta ni sección (gráfico y actividades se quedan donde las dejes). Cada tarjeta se dibuja con 2 px de aire por lado, así que dos pegadas quedan a 4 px y, si querés más margen, dejás casilleros libres entre ellas (los puntitos de edición marcan cada 4 pasos). Persistencia: `cols`/`x` en 48avos, `rows`/`y` en pasos de 8 px; migración única `stats_grid_fine` (los valores viejos se multiplican ×4). Mínimos en pasos: racha y récords 12×12, gráfico y actividades 24 columnas, el resto 8×8.
- **Beta 40** — *Estadísticas*: (1) tarjeta **Objetivo de hoy** (`daygoal`): «1h30 de 4h00 · 38 %» con barra de progreso hacia el objetivo del día de hoy (siempre hoy, aunque se mire otra semana o mes; «cumplido» al llegar; solo aparece si hoy hay objetivo; click = detalle). Se suma una sola vez a las tarjetas ya armadas (`stats_daygoal_added`) y va al primer hueco libre; en la avanzada por defecto ocupa un lugar en la fila de sesiones/foco/objetivos/arranque. (2) **Perfiles de diseño**: en el modo edición, botón *Perfiles ▾* (muestra «Perfil: nombre» cuando hay uno activo): lista de perfiles (click carga; el activo con tilde), *Guardar el diseño actual como…*, *Actualizar «nombre»…* y *Borrar perfil ▸*. Un perfil guarda las tarjetas y la grilla de las **dos** vistas (simple y avanzada) en `stats_profiles` (JSON: `gs/cs/ga/ca`); el activo en `stats_profile_active`. Solo PC.

- **Beta 41** — *Panel del objetivo y accesos al anotador*: (1) **Guardar / Quitar arriba**, justo debajo de la cabecera (antes estaban al final y con muchos pomodoros había que scrollear). (2) El tip («click derecho en un día…») pasó a tooltip del título. (3) Botones chicos **Anotador** y **Libreta** al lado del título «Objetivo del día» (el de Anotador queda marcado cuando la aleta está abierta). (4) «↺ Repetir el de ayer» es un link chico a la derecha de «CUÁNTO» (el detalle en el tooltip) y «REPETIR» comparte renglón con su selector. (5) Anotador y libreta **sin pasar por el objetivo**: ícono de libreta en la barra (`TbNotes`), tecla `D` (anotador del día, solapa Diario), `L` (libreta) y entradas en el menú ⋯. Se mantiene el diario (ánimo y nota) dentro del panel. El scroll del panel se conserva. Nuevo ícono `Id::Notebook`.

- **Beta 42** — *Recreo guardado*: ya no se acumula. Al saltear un recreo queda guardado **solo ese** (su duración, no la suma de los anteriores); si salteás otro, se reemplaza; tomar un recreo lo pone en cero (y el del día anterior no vale). El botón dice «Recreo guardado · 16m» (antes «Tomar recreo guardado (16m)» se cortaba contra «↺ Reiniciar»).

- **Beta 43** — *Panel del objetivo*: Guardar / Quitar vuelven abajo, en el lugar donde estaba el botón «Anotador ▸» (que se sacó: el anotador se abre desde el botón chico del título, el ícono de la barra o la tecla `D`).

- **Beta 44** — *Panel del objetivo*: por pomodoros con más de un bloque se saca el renglón «15 pomodoros · 7h30» (redundante con los cuadraditos y con «7h30 de estudio · ≈ 9h22 con recreos») para que todo entre sin scroll. Con un solo bloque, o por tiempo («≈ 8 pomodoros de 25m»), se conserva.

- **Beta 45** — *Libreta rehecha como bloc de notas* (`ui/Libreta`, `core/Notebook`): (1) El texto ocupa toda la aleta y scrollea sin límite; ya no hay lista de páginas ni campo de título. Arriba, **una sola barra**: 🔍 buscar · selector de página · ＋ página nueva · ⋯ (renombrar, fijar/soltar, exportar, borrar). Las páginas son opcionales: si no creás otra, hay una sola («Notas»). Selector estable (fijadas primero, después en orden de creación). (2) **Buscador** (Ctrl+F o 🔍): busca en todas las páginas, lista los resultados con un fragmento («…texto…  —  Página») y al elegir uno abre la página y deja **seleccionada** esa coincidencia (Esc cierra). (3) **Formato**: negrita (Ctrl+B), cursiva (Ctrl+I), subrayado (Ctrl+U), tachado (Ctrl+Shift+X), color del texto y resaltado (click = el último usado; la flechita elige entre 8 colores con variantes para tema oscuro y claro, más «Color normal»/«Quitar resaltado»; Ctrl+Shift+H resalta), tamaño (Chico / Normal / Grande / Título), lista con viñetas, casilla ☐ (`- [ ]`, tildable con un click) y «Tx» (quitar formato). Pegar siempre entra como texto plano. (4) **Guardado**: `notebook_pages.html` (columna nueva, `addColumnIfMissing`, sin subir el esquema) guarda el formato; `body` sigue siendo el texto plano (búsqueda, exportar, informe). Las páginas viejas (solo texto) se abren igual. (5) Recuerda la última página (`libreta_page`) y la posición del cursor (`libreta_pos`). Corrige que una cadena nula se guardaba como NULL.

- **Beta 46** — *Estadísticas, semana contra semana*: (1) La tarjeta **Estudio** suma una tercera línea gris: «sem. ant. 12h15 · faltan 3h10» (o «· superada»): el total de la **semana anterior completa** contra lo que llevás de la semana en curso, siempre relativo a hoy y respetando el filtro de actividad (`studyPrevWeek`). La tarjeta crece un poco (base 180×116). (2) Botón **⇅ Libre / ⇅ Fija** en la barra de Estadísticas (solo Semana y Mes; `stats_fixed_scale`). *Libre* (como antes): cada gráfico de «Horas por día» ajusta su altura a su propio máximo. *Fija*: el máximo de la escala es el mayor día de todo el historial (o el mayor objetivo cargado, el que sea más alto), así que las mismas horas miden lo mismo en todas las semanas y meses y se pueden comparar a ojo al ir con las flechas (`StatsData::fixedScale/scaleRef`).

- **Beta 47** — *«Comparar semanas» dentro del gráfico*: el botón «⇅ Fija / Libre» sale de la barra de arriba (que apretaba las pestañas de período) y pasa a ser una **pastilla en el título de «Horas por día»**: «⇅ Comparar semanas» (en Mes, «Comparar meses»). Apagada, gris y discreta (escala libre, cada gráfico a su máximo); prendida, resaltada con tilde («✓ ⇅ Comparar semanas») y con la referencia «barra entera = 4h00» al lado. Es una zona del propio gráfico (`scale`), así que se mueve con la tarjeta en el modo edición y desaparece si se oculta; mientras se edita el diseño no responde al click. Mismo funcionamiento (`stats_fixed_scale`).

- **Beta 48** — *Pastilla de escala, afinada*: se llama **«Cambiar escala»** (en Semana y en Mes). Sin tilde y sin el texto «barra entera = …»; apagada es gris y discreta, prendida se rellena y el texto sube de tono. El ícono es una **flecha doble vertical dibujada con antialiasing** (el glifo «⇅» salía pixelado) y el texto también se dibuja suavizado. El tooltip vuelve al explicativo («libre: cada semana usa su propio máximo / misma escala: las mismas horas miden lo mismo en todas las semanas»).

- **Beta 49** — El ícono de «Cambiar escala» pasa a ser una **reglita vertical** (línea fina con 5 marcas largas y cortas alternadas, trazo de 1,1 px) en lugar de la flecha doble, que se veía gruesa.
- **Beta 50** — La meta del día admite **separadores opcionales** con `|` (ej. `6x30 | 5x20`): en la grilla y en la vista previa del panel se dibuja una barrita fina, redondeada y gris suave entre los dos grupos, con un poco de aire extra. No hace falta usarlos; no cambian tiempos ni cuentas. Sólo en el modo texto (el modo filas no los conserva) y la app móvil los ignora.
- **Beta 51** — *Recreo largo programado* (almuerzo, etc.): el separador acepta un recreo, `|60` (minutos), `|@13:00` (hora fija) o `|60@13:00` (ambos; con hora sola dura 60). Al terminar el último pomodoro del grupo —o, si tiene hora, el primero que termina pasada esa hora— el recreo que se ofrece pasa a ser ese (editable con − / +); si lo salteás se vuelve a ofrecer, si lo tomás queda hecho para ese día (`lb_<día>_<n>`) y después vuelve el recreo normal. Solo en modo texto, solo por pomodoros, solo PC. También: el texto de ayuda del panel hace salto de línea y ya no ensancha el panel.
- **Beta 52** — El recreo largo admite **nombre**: `|almuerzo 60@13:00` (el nombre va primero, es opcional, hasta 24 letras). Al pasar el mouse por la barrita de la grilla, tooltip «Almuerzo · 1h · 13:00» (o «Recreo largo · 1h»); al terminar el bloque, el visor dice «ALMUERZO» en vez de «RECREO» y el play «Iniciar almuerzo». Sin nombre, todo igual que la beta 51.
- **Beta 53** — Se **saca la hora fija** del separador (`@13:00`; si quedó en una meta guardada se ignora). El recreo largo es solo `|60` o `|almuerzo 60` (nombre opcional; con nombre y sin minutos dura 60): se ofrece al terminar el último pomodoro del grupo anterior. Tooltip de la barrita «Almuerzo · 1h». Arregla el campo de pomodoros del panel, que quedaba chiquito, y la ayuda vuelve a ser «Cantidad x minutos, separados con +» (el detalle de `|` va en su tooltip).
- **Beta 54** — Corrige que el campo de pomodoros del panel Objetivo se achicaba (a veces al ancho de su ayuda) al abrir o guardar: la pila de páginas ya no se fuerza a su tamaño sugerido (`adjustSize`) y se expande al ancho del panel.
- **Beta 55** — *Estadísticas › Mes*: el botón «30 días» / «Calendario» abre un menú: **Calendario** o **últimos 30, 60, 90, 180 o 365 días** (`month_days`, la ventana siempre termina hoy; las flechas saltan de a ese largo). En ventanas largas las barras se afinan, se sacan las rayitas de objetivo y el eje muestra solo los meses (con el año en enero) en vez de los días; el título dice «365 días · 5 dic 2025 – 4 dic 2026».
- **Beta 57** — La tarjeta *Concentración* ya no pisa el texto: el valor es solo «58 / 100» y las pausas van en el título («Concentración · 35 pausas»); la etiqueta («Con interrupciones») queda en el detalle.
- **Beta 56** — *Concentración (pausas)* y *distracciones*:
  - **Concentración** (`insights::pomoPauses/concentration`, sin esquema nuevo): se calcula de las pausas con un pomodoro en curso (`Interval` Pause) que caen dentro de cada pomodoro terminado con cronómetro (no los manuales) de 1 min o más: cuántas, cuánto duró cada una y **en qué parte del pomodoro** (0 % = al arrancar, 100 % = al terminar; se resume en tercios: principio / mitad / final). Puntaje de cada pomodoro = 100 × (1 − 2 × pausa/estudio − 0,05 × pausas), mínimo 0 (una pausa de 2 min en 25 min ≈ 79); el total se pondera por lo estudiado: ≥ 90 «Muy concentrado», ≥ 75 «Concentrado», ≥ 55 «Con interrupciones», menos «Disperso».
  - **Estadísticas**: tarjeta nueva *Concentración* (`concentration`, solo vista avanzada; se suma una vez a las avanzadas ya armadas, `stats_conc_added`): «81 / 100 · Concentrado · 12 pausas». Click = detalle (puntaje, pomodoros sin pausas, pausas y por pomodoro, tiempo en pausa, duración promedio y más larga, en qué parte del pomodoro y los que más pausas tuvieron).
  - **Informe**: tarjeta *Concentración* en `informe.html` (resumen, momento de las pausas y mes a mes) y ficha en el Resumen; `dias.csv` suma «pausas», «minutos en pausa» y «concentración (0-100)»; `pomodoros.csv` suma esas tres columnas por pomodoro (cada pausa ya salía como fila «recreo indebido (pausa)» con su hora).
  - **Distracciones**: la tolerancia de «Es importante» es configurable (*Ajustes › Cronómetro › Distracciones › Tolerancia de «Es importante»*, `guard_snooze_min`, 10 min por defecto, 1–240). En el cartel rojo, **«Volver al pomodoro»** pasa a ser el botón principal y además **minimiza la ventana que te distrajo** (WhatsApp, etc.; solo Windows); «Es importante · no avisar por N min» queda chico, abajo a la izquierda.
- **Beta 39** — *Uso de apps en los datos* (PC): (1) **Informe completo**: nueva sección «Uso de programas» en `informe.html` (últimos 30 días y todo el historial: programa, con un pomodoro, fuera, total, %, barra roja/gris; en navegadores, por sitio) y archivo nuevo `programas.csv` (fecha;programa;con un pomodoro (min);fuera de un pomodoro (min);total (min)); `dias.csv` suma «programa más usado» y «uso de programas (min)». Solo si hay datos de uso. (2) **Evolución**: tarjeta nueva «Programas más usados» (top 8 de la ventana, barra roja = con un pomodoro, gris = fuera) y, en el detalle de cada día de la línea de tiempo, «Programas: …» con los 3 más usados. El uso de apps sigue siendo solo de la PC (no se sincroniza).
- **Celu (beta 39)**: se alinea con la PC: el próximo pomodoro y los cuadraditos fantasma usan lo que falta con el resto al final de la cola (`goals::remainingBlocks`, 7.0-b) y la hoja del objetivo trae **↺ Repetir el de ayer**. Los topes de pausa/tiempo muerto (beta 34/35) ya vienen en el motor compartido (`src/core`). Lo demás de la 7.0 (arranque de mañana, uso de apps, tarjetas de Estadísticas en grilla, Evolución) es solo de la PC.
- **Beta 38**: en el panel *Objetivo*, debajo de «CUÁNTO», el botón **↺ Repetir el de ayer (4×25m)** (o «el del día anterior» si no es hoy) aparece cuando el día anterior tenía un objetivo (el que le corresponda, también si venía de una repetición): lo carga en el formulario y lo guarda para ese día, solo ese día (con actividades y duraciones tal cual). Se puede cambiar después como cualquier objetivo.
- **Beta 37**: *Evolución*: con ventanas de hasta 31 días, el gráfico de tiempo pasa a ser una **línea de tiempo por día** («Cuándo hubo actividad, día a día»): una fila por día, eje de horas desde el inicio del día (`day_start_hour`) hasta el siguiente (marcas cada 4 h), con los momentos reales pintados (estudio desde el inicio de cada pomodoro, recreos, pausas y tiempo muerto con sus topes); lo vacío es inactivo. A la derecha, las horas con actividad de cada día; la frase da el promedio por día y el día más largo; el detalle (hover/click) trae todo el reparto incluido el inactivo. Con ventanas más largas vuelve el apilado (estudio / recreos / recreo indebido / tiempo muerto, sin el inactivo, escala propia). Reemplaza al gráfico de 24 h de la beta 36.
- **Beta 36**: el gráfico «Las 24 h de cada día» muestra el día entero (eje 0–24 h): se agrega **inactivo** como quinto tramo (gris muy oscuro) que completa las 24 h, así se ve cuántas horas hubo alguna actividad (estudio + recreos + recreo indebido + tiempo muerto); la frase dice «Con alguna actividad: X de 24 h por día», el detalle de cada barra también, y el gráfico es más alto (+70 px). Hoy (en curso) no se completa hasta las 24 h.
- **Beta 35**: *Evolución*: los tres gráficos semanales (recreo indebido, tiempo muerto, inactivo) se reemplazan por **uno apilado** «A dónde se fue el tiempo»: por día (ventanas de hasta 100 días) o promedio diario por semana (ventanas largas), apilando estudio / recreos / recreo indebido (ámbar) / tiempo muerto (gris), con leyenda, el día de hoy más claro (en curso) y el detalle al click (incluye el inactivo, que no se apila porque taparía todo). La frase da los porcentajes sobre lo que estuviste en sesión y el inactivo por día. «Metas semanales»: sin semana completa dice «Todavía no hay una semana completa con meta anotada». En vivo, la pausa con un pomodoro en curso deja de sumar al llegar al tope (`SessionController::addToInterval`).
- **Beta 34**: **topes de pausa y tiempo muerto** (se aplican al leer los intervalos, así corrigen también el historial sin borrar nada): una *pausa con un pomodoro en curso* cuenta como recreo indebido hasta `pause_cap_min` (30 min por defecto, Ajustes › General › *Una pausa cuenta como indebida hasta*); el *tiempo muerto* cuenta hasta `session_gap_min` (el mismo de «una pausa más larga corta la sesión», 60 min). Lo que pasa del tope (pausa olvidada toda la noche, PC dormida) cae solo en *Horas inactivas*. Motivo: dos pausas olvidadas (13 h y 9 h) inflaban el recreo indebido de la semana a 23 h.
- **Beta 33**: (1) ↺ *Reiniciar* sale del visor rojo: botón de texto entre *Terminar recreo/Me voy* y el pie del reproductor, solo con un pomodoro corriendo o en pausa. (2) *Uso de apps* viene prendido por defecto (`apptrack_on` = 1; quien lo apagó a mano lo conserva apagado). (3) En las tortas los navegadores se separan por sitio según el título de la pestaña (`appusage::label/siteOf`): «chrome · YouTube», «chrome · Instagram», lo que no se puede identificar va a «otros sitios»; funciona también con lo ya guardado (se agrupa al leer). (4) Tarjeta *Estudio*: el total del período en grande, abajo «hoy …» (y «semana …» si no se mira la semana) y, más chico y gris, «ayer … · te faltan …» o «· superado». (5) «Me voy» ofrece el arranque de mañana solo a partir de una hora (`startgoal_offer_hour`, 21 por defecto, hasta que empieza el día; Ajustes › General); el arranque se puede cargar siempre desde ⋯ › *Arranque de mañana…*. La vista avanzada por defecto sube las tarjetas de arriba a 14 pasos de alto.
- **Beta 32**: diseños por defecto distintos. **Simple** = el que armó el usuario (racha 16×20, estudio 12×20 y récords 20×28 arriba; foco, marca y meta semanal debajo; gráfico y actividades de ancho completo). **Avanzada** = filas prolijas de ancho completo (racha/estudio/récords; recreos/tiempo muerto/recreo indebido/inactivas; sesiones/foco/objetivos/arranque; marca/meta semanal/nivel; gráfico; actividades). Se aplican al estrenar o con *Restablecer*; una vista avanzada que nunca se acomodó a mano pasa una sola vez al diseño nuevo (`stats_adv_tidy`); lo que ya armaste a mano no se toca.
- **Beta 31**: el alto máximo de las tarjetas sube de 24 a 64 pasos (512 px) para poder estirarlas hasta tocar a la vecina (antes se frenaban a 192 px).
- **Beta 30**: al soltar una tarjeta, la que movés o estirés gana el lugar (antes, al soltar, perdía contra las que ya estaban y saltaba a otro sitio); las que pisa se corren hacia abajo. **Imán de bordes**: al mover o estirar, un borde que queda a menos de 3 pasos (24 px) del borde de una tarjeta vecina se pega solo a él (queda sin margen); para dejar aire, soltá más lejos.
- **Lugar libre (beta 23)** (la parte de la gravedad quedó reemplazada por lo de arriba): al mover o estirar algo, todas las tarjetas visibles quedan con lugar propio (`x` en doceavos, `y` en filas) y se pueden soltar en cualquier casillero: la que se mueve se acomoda primero, las que chocan se corren hacia abajo y al final todas «suben» hasta apoyarse (sin huecos de más; la que se arrastra recién sube al soltar, con el resorte). Las tarjetas sin lugar (nuevas o que volvieron) van al primer hueco libre. Se ven flechitas de dos puntas en el borde derecho, el inferior y la esquina (el alto del gráfico de Día/Año no se estira). Margen de abajo de la página: 6 px.
- Se guarda en `stats_grid_simple|adv` (`id:columnas:filas[:x:y],…` en orden; lo que falte vuelve al final con su tamaño). **Migración** única (`stats_grid_migrated`): se conserva el orden de los paneles viejos y lo que estaba oculto; los tamaños S/M/L no se trasladan. *Restablecer* borra el diseño y las tarjetas elegidas de esa vista.

## Mejoras 6.4 (beta 16, PC)
- **Informe completo** (`core/Report`): en Estadísticas › ⤓ › *Informe completo*, se elige una carpeta y se crea `UltimateTracker informe AAAA-MM-DD/` con `informe.html` (se abre solo en el navegador; autocontenido, gráficos en SVG, imprimible a PDF), `pomodoros.csv` (como el export anterior, con notas), `dias.csv` (por día: estudio, pomodoros, recreos, indebido, inactivo, sesiones, ánimo y nota del diario), `actividades.csv` y `libreta.txt`. Siempre todo el historial. El HTML trae resumen, semana/mes/año a año con % y tendencia (tablas completas), día a día, mapa de calor, por actividad, ánimo, diario, notas de pomodoros, libreta y rutina. Los textos del usuario van escapados. Los exports CSV anteriores siguen en el mismo menú.

## Mejoras 6.3 (beta 13, PC)
- **Evolución · mapa de calor semanal/horario** (`insights::rhythm`): matriz día de la semana (por día lógico, 0 = lunes) × hora del reloj; el tiempo de cada pomodoro se reparte por hora desde su inicio real (sin descontar pausas). Columnas desde la hora de inicio del día; promedio por día de cada día de la semana (días transcurridos desde el primer dato) a la derecha. Ventana: `min(rango elegido, 90 días)`, es decir, al menos 90 días. Frase: mejor franja de 2 h y mejor día. Disposición: días en el eje X, horas en el Y (solo desde una antes de la primera hora con datos hasta una después de la última); color por puesto de la celda entre las que tienen estudio (no por valor bruto) para separar los picos, rampa fondo → acento → acento claro, la celda máxima con contorno, el mejor día en negrita; promedio por día arriba de cada columna, nombres de los días abajo y horas crecientes de abajo hacia arriba.

## Mejoras 6.2 (beta 12, PC)
- **Evolución · progreso por período**: tarjeta arriba de las fichas con selector *Semana a semana | Mes a mes | Año a año* (`stats/evo_gran`, independiente del rango). Últimos 12 períodos (10 años) desde el primer día con datos; barra = horas del período, % contra el anterior solo entre períodos completos, recta de mínimos cuadrados sobre los completos y frase con el último período y la pendiente (estable si |pendiente| < 3 % del promedio). El período en curso va más claro y queda fuera del % y la tendencia. Necesita ≥2 períodos completos.

## Mejoras 6.1 (beta 11, PC)
- **Evolución**: pastillas 7 / 15 / 30 / 90 días / 12 meses / Todo. Ventana de comparación = período elegido (en "Todo", entre 7 y 30 días según los datos); se carga aparte el período anterior de igual largo (`m_cmp`, 2×largo días). Las fichas muestran promedio diario, "↑ X % vs <período> antes", diferencia por día y totales. Sólo se cuentan los días desde el primero con datos; hacen falta ≥3 días previos. `insights::trend` pide ahora ≥7 días recientes y ≥7 previos (antes 21 y 14). La tendencia usa la misma ventana.

## Mejoras 6.0 (beta 10, PC)
- **Volver a la vista principal**: desde Estadísticas o Actividades, el botón *acercar* de la barra vuelve a la vista principal (tooltip «Volver a la vista principal»).
- **Tres vistas de actividad** (el selector de abajo de la grilla, `live_scope`): **Esta actividad** (solo sus pomodoros) → **Todo el día · por actividad** (todo, separado por actividad aunque en Ajustes esté sin agrupar) → **Todo el día · junto** (todo, sin separar: menos ruido). Rota con un click y se recuerda.
- **Personalizar estadísticas, por tarjeta**: se saca el botón *Personalizar*; ahora está en el menú ⋯ (*Personalizar estadísticas*, solo dentro de Estadísticas). Cada tarjeta suelta (Racha, Estudio, Foco %, Recreos, Recreo indebido, Horas inactivas, Sesiones, Objetivos, Marca de hoy, Meta semanal, Récords, Nivel global) tiene una ✕ para sacarla y *＋ Tarjetas* para agregarlas; las franjas siguen con ocultar / ▲▼ / S-M-L. **La vista simple y la avanzada tienen cada una su propio diseño** (`stats_cards_simple|adv`, `stats_layout_simple|adv`); *Restablecer* vuelve la vista actual a sus valores. Simple arranca con Racha, Estudio, Foco, Objetivos, Marca, Meta semanal y Récords; Avanzada, con todas.
- **Rutina en semana y mes**: botón *Rutina* en la barra de fecha (solo semana y mes, `routine_layer`) que muestra los eventos como barritas de color por categoría (hora + nombre en semana; «+N más» si no entran). Click derecho en un día › *Agregar a la rutina…*; click en una barrita la edita; click derecho en ella, editar o agregar otro. Ventanita estilo Google Calendar (título grande, categoría con color, horario, repetir: no se repite / todos los días / lunes a viernes / cada semana / personalizar, «termina el…», borrar). Al guardar, la capa se prende sola. Lo mismo se usa desde *Ajustes › Rutina*.
- **Libreta** (anotador permanente): la aleta de la derecha ahora tiene dos solapas, **Diario** (la hoja del día, como antes) y **Libreta** (`L` o ⋯ › Libreta): páginas con título y texto que quedan hasta que las borres, con buscador, fijar páginas arriba, casillas (`- [ ]` se tilda con un click) y exportar todo a .txt. Se guarda sola (tabla `notebook_pages`, esquema v12), entra en la copia de seguridad y no depende del día. Solo PC por ahora.
- **Beta 58** — Arregla las barritas de la meta en la grilla cuando ya hay pomodoros hechos: con separadores, lo hecho llena los grupos **en orden** (antes se descontaba del final de la cola y las barritas quedaban corridas o desaparecían). Sin separadores todo sigue igual.
- **Beta 59** — Las barritas de la meta también se dibujan **entre los pomodoros ya hechos** (antes sólo entre los grises): va antes del primer pomodoro que arranca con lo acumulado ≥ al borde del grupo, así los de 29' o 22' no la corren. Si el borde cae justo entre el último hecho y el primer gris, la barrita queda ahí.
- **Beta 60** — Pestaña **Colección** en Estadísticas (después de Año/Evolución, también en la vista simple): todos los pomodoros hechos juntos, cada uno con su tamaño según los minutos (y el color de su actividad), dentro de cajas de cartón de **10 h**. La caja abierta muestra lo que llevás; las completas quedan en el estante de la derecha. Botón **Reproducir**: arranca de cero y los pomodoros caen de a uno en orden cronológico; al llegar a 10 h la caja se cierra (solapas + cinta), suena un sonido nuevo (`box_close.wav`, respeta el interruptor de sonido de logros) y se va al estante; con muchas cajas los cierres se aceleran. *Detener* y *Saltar al final* mientras reproduce. Respeta el filtro de actividad. Código: `CollectionView`; sonido generado en `tools/make_sounds.py`.
