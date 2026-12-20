# Manual de UltimateTracker

**Pomodoros y horas de estudio, en una ventana chica.** Cada pomodoro es un cuadradito que se va llenando mientras estudiás. La app cuenta tus horas por materia como el contador de horas de un videojuego y te acompaña camino a las 10.000 horas.

![UltimateTracker](captura-dia.png)

## Descargar

1. Entrá a [**Releases**](https://github.com/LucaSalviani/UltimateTracker/releases) y bajá el último **`UltimateTracker-…-setup.exe`**.
2. Abrilo y seguí el instalador. Se instala solo para tu usuario, no pide permisos de administrador y te deja un acceso directo en el escritorio.
3. Si Windows muestra **"Windows protegió tu PC"**, tocá **Más información → Ejecutar de todas formas**. Aparece porque la app todavía no está firmada; es normal en una beta.

> Funciona en **Windows 10 y 11 (64 bits)**. Si preferís no instalar nada, en el mismo lugar está la versión portable en `.zip`: descomprimila y abrí `UltimateTracker.exe`.

## Primeros pasos

1. **Creá tus actividades.** En el menú **⋯ → Actividades** agregá tus materias o temas (por ejemplo *Facultad → Física II*). Podés anidarlas y elegirles un color.
2. **Elegí la actividad y la duración.** Arriba del cronómetro elegís en qué vas a trabajar. La duración se cambia con los botones **− / +**, con la rueda del mouse o haciendo click en el tiempo para escribirla.
3. **Dale play** (o apretá **Espacio**). El cuadradito se va llenando. Cuando termina suena un aviso y elegís si tomarte un recreo, y de cuánto, o seguir con otro pomodoro.
4. **Mirá cómo venís.** Abajo de la grilla ves los pomodoros y el tiempo de hoy. En **Estadísticas** (el ícono de barras) tenés el día, la semana, el mes y el año.

## Lo que trae

- **Pomodoros a tu medida:** la duración que quieras, y cada uno arranca cuando vos le das play.
- **Recreos con alarma.** El tiempo muerto entre un pomodoro y otro, sin recreo ni estudio, se anota aparte como "recreo indebido" para que lo veas. Cuando terminás de estudiar, **Me voy** (debajo del reloj) cierra la sesión y lo que sigue no cuenta como recreo indebido.
- **Objetivo del día:** decí qué querés lograr hoy (tecla **G**) y la grilla te muestra lo que falta. Te dice cuánto es de estudio y cuánto con los recreos. Se puede repetir todos los días o algunos días de la semana.
  - *Separadores:* en el modo texto podés poner `|` entre grupos (ej. `6x30 | 5x20`) y se dibuja una barrita fina entre ellos en la grilla. Es opcional y no cambia las cuentas. Lo que vas haciendo completa los grupos en orden, así las barritas quedan siempre donde van.
  - *Recreo largo:* `|60` o con nombre `|almuerzo 60` (ej. `6x30 |almuerzo 60 5x20`). Al terminar el bloque anterior te ofrece ese recreo en vez del normal; el nombre se ve al pasar el mouse por la barrita y en el reproductor.
- **Tarjeta del día:** la primera vez que abrís la app en el día, cómo te fue ayer, tu racha, los comodines que te quedan y con qué actividad arrancás.
- **Estadísticas** por día, semana, mes y año, con mapa de calor, rachas y la opción de exportar todo a Excel (CSV).
- **Hitos para motivarte:**
  - *Todos los días:* marca de bronce, plata y oro según las horas, rachas y récords personales.
  - *Cada semana:* una meta de horas que se va llenando abajo de la grilla.
  - *A largo plazo:* etapas por materia camino a las 10.000 h, de **Novato** a **Maestro**, y un nivel global con todo lo que estudiaste.
- **Siempre a mano:** ventana chica para tener al costado, mini reproductor flotante (**M**), modo pantalla completa (**F11**) y la opción de esconderla contra el borde de la pantalla.
- **A tu gusto:** temas oscuro y claro en varios colores, distintos estilos de cuadraditos, festejos y sonidos. Todo se cambia en **⋯ → Ajustes**.

![Estadísticas](captura-estadisticas.png)

### Novedades de la beta 6
- **Anotador**: en el panel Objetivo, botón *Anotador*. Una hoja libre por día para lo que querés hacer y cómo te fue, con tu ánimo de 1 a 5. Si te molesta, apagalo en Ajustes › General y vuelve el diario de antes.
- Al tocar **Me voy**, la app te pregunta cómo te fue.
- **Estadísticas más tranquilas**: el detalle de cada dato aparece solo al hacer click (nada de carteles al pasar el mouse) y hay vista **Simple** (por defecto) o **Avanzada** (suma la línea de promedio y más datos). El botón **ⓘ** vuelve a activar la info al pasar el mouse.
- **Ajustes ordenados** en grupos, con lo avanzado plegado.

### Novedades de la beta 5
- **Marcar un pomodoro a mano**: click derecho en el cuadradito › *Marcar como hecho*. Cuenta igual y queda con un triangulito de "manual".
- **Pausar el recreo**: el tiempo en pausa cuenta como recreo indebido.
- **Objetivo en minutos**: los cuadraditos fantasma se ajustan a lo que te falta; el recreo guardado se borra al tomar un recreo.
- **Mapa de calor nuevo** (horas, pomodoros, objetivo, indebido, inactivo) y gráfico del mes con letras y detalle al pasar el mouse.
- **Evolución**: pestaña nueva en Estadísticas con tendencia, recreo indebido, horas inactivas, metas semanales y ánimo.
- **Diario del día**: en Objetivo, una nota y cómo te va hoy (1–5). El historial de metas semanales empieza desde esta versión.
- Festejo al romper un récord.

### Novedades de la beta 19
- **Uso de apps** (⋯ → *Uso de apps…*): anota qué programa y qué ventana usás en la compu, y te lo muestra en dos tortas (con un pomodoro corriendo / fuera de uno) por día, semana o mes. Viene apagado: se prende en *Ajustes → Sistema*. Solo cuenta mientras UltimateTracker está abierta (aunque esté en segundo plano) y no suma si pasan 3 minutos sin tocar teclado ni mouse. Todo queda en tu PC; hay un botón para borrarlo.
- **Cerrar la ventana no cierra el programa**: queda en segundo plano en la bandeja. Para cerrarlo del todo usá ⋯ → *Salir* (o el ícono de la bandeja). Se cambia en *Ajustes → Sistema*.
- **Arranque de mañana**: al tocar **Me voy** te propone una hora de arranque y una tarea mínima (por ejemplo 8:00 y 2 pomodoros de una actividad). También está en ⋯ → *Arranque de mañana…*. Cuenta como cumplido si el primer pomodoro empieza hasta 15 minutos después de la hora y hacés lo mínimo. El saludo te cuenta cómo te fue con el de ayer y Estadísticas tiene la tarjeta *Arranque*. Se apaga en Ajustes.
- **Recreo indebido** ahora es solo lo que pausás con un pomodoro en curso. Lo de antes (demoras entre pomodoros, recreos pasados de tiempo) se llama **Tiempo muerto**; tienen tarjetas separadas. Lo registrado antes de esta versión queda todo en «Tiempo muerto».
- **Reiniciar pomodoro**: el botón ↺ en la esquina del visor (aparece con un pomodoro en marcha) descarta lo corrido y arranca de cero, con confirmación.

### Novedades de la beta 18
- **Objetivo**: ahora se carga por pomodoros (se cambia a por tiempo en *Ajustes › General › Estilo del objetivo*). Cada fila admite su actividad (ej. 3×25 de Sistemas Operativos + 3×25 de ADS). Debajo ves «Arrancás ahora… · terminás ≈ HH:MM» (solo informativo).
- **Pomodoros de duración rara**: lo que sobra se descuenta del final de la cola (4×25 con un primero de 40 → 25, 25, 10).
- **Mínimo diario de pomodoros** (*Ajustes › Hitos*): se ve debajo de la meta semanal.

### Novedades de la beta 17
- **Tus récords** ahora está arriba, junto a Estudio, y se lee completo («Más horas en un día», «Semana con más horas», «Racha más larga»). El **Foco** pasó a la franja de abajo.
- **Exportar** se movió al menú ⋯ (Exportar ▸), y el menú quedó ordenado por secciones.
- **Libreta**: botón ⤢ para agrandarla como un bloc de notas.

### Novedades de la beta 16
- **Informe completo**: Estadísticas › botón ⤓ › *Informe completo*. Elegís dónde guardarlo y se crea una carpeta con `informe.html` (se abre solo: resumen, gráficos semana/mes/año, día a día, mapa de calor, actividades, ánimo, diario, notas de pomodoros, libreta y rutina; para PDF: imprimir › Guardar como PDF) más `pomodoros.csv`, `dias.csv`, `actividades.csv` y `libreta.txt` para Excel. Siempre incluye todo el historial.

### Novedades de la beta 13
- **Evolución › Cuándo estudiás**: mapa de calor con los **días de la semana** (columnas) y la **hora del reloj** (filas; solo las horas en las que estudiás). Cuanto más rojo y más claro, más estudiaste en esa franja; los picos se destacan fuerte y el más alto lleva un contorno. Arriba de cada columna, el promedio por día de ese día de la semana (el mejor, en negrita); abajo, los días, y las horas van creciendo de abajo hacia arriba. La frase de arriba dice tu mejor franja de 2 horas y tu mejor día. Mira los últimos 90 días como mínimo (más si elegís 12 meses o Todo) y respeta el filtro de actividad. Pasá el mouse o hacé click en una celda para ver las horas exactas.

### Novedades de la beta 12
- **Evolución › Semana a semana / Mes a mes / Año a año**: arriba de todo, las horas de cada semana (12), mes (12) o año, con el **% contra el período anterior** sobre cada barra, una **recta de tendencia** y una frase ("Última semana completa: 8h00 (−40 % vs la anterior). Tendencia: +24m por semana"). La barra clara es el período en curso: no entra en el % ni en la tendencia hasta que termina. Pasá el mouse o hacé click en una barra para ver horas, pomodoros y promedio por día.

### Novedades de la beta 11
- **Evolución**: períodos de **7, 15, 30, 90 días, 12 meses y Todo**. Cada ficha compara el período elegido con el anterior de igual largo ("↑ 42 % vs 30 días antes") y muestra la diferencia por día y el total ("+21m por día · total 35h45 (antes 25h10)"). Sirve para ver si este mes estudiaste más y cuánto. Sólo cuentan los días desde que empezaste a usar la app, y alcanza con unos días de datos previos.

### Novedades de la beta 10
- **Acercar vuelve**: en Estadísticas, el botón de acercar te lleva de nuevo a la vista principal.
- **Tres vistas de actividad** debajo de la grilla: *esta actividad*, *todo el día por actividad* y *todo el día junto* (sin separar).
- **Personalizar las estadísticas** ahora está en el menú ⋯ cuando estás en Estadísticas: sacás tarjetas sueltas con la ✕, las volvés a poner con *＋ Tarjetas*, y la vista simple y la avanzada tienen cada una su diseño.
- **Rutina en el calendario**: botón *Rutina* en semana y mes; click derecho en un día para agregar un evento (como Google Calendar).
- **Libreta**: la aleta tiene dos solapas, *Diario* (atajo `D`, o el ícono de libreta de la barra) y *Libreta* (atajo `L`), un bloc de notas permanente con formato (negrita, cursiva, subrayado, tachado, color, resaltado, tamaño, viñetas), buscador en todas las páginas, casillas y exportar.

### Novedades de la beta 9
- **Personalizar las estadísticas** (⋯ → *Personalizar estadísticas*, dentro de Estadísticas): cada tarjeta y cada sección (Gráfico, Actividades) se **arrastra** para cambiarla de lugar y se **estira desde el borde derecho, el inferior o la esquina**, como una ventana, encajando en una grilla muy fina (pasos de 8 px; los puntos marcan cada 4 pasos). Cada tarjeta, incluidos el gráfico y las actividades, queda exactamente donde la soltás y con el margen que elijas: pegadas o con el hueco que quieras (podés dejar huecos o apilarlas todas en hilera, como los íconos de Android); si dos se pisan, la de abajo se corre. Al pasar el mouse por cualquier borde o esquina de una tarjeta, el cursor cambia a la flecha doble y se puede estirar desde ahí. Los bordes se pegan solos a los de las tarjetas vecinas cuando quedan cerca (a menos de unos 24 px); si querés un margen, soltá un poco más lejos. Al soltar, todo se acomoda con un pequeño rebote. La ✕ saca una tarjeta y *＋ Tarjetas* la devuelve; *Restablecer* vuelve a como venía; *Listo* termina. La vista simple y la avanzada guardan cada una su diseño.

### Novedades de la beta 8
- **Sesiones**: en Estadísticas (vista avanzada) ves cuántas sesiones tuviste. Una sesión termina con «Me voy» o con una pausa larga (se cambia en Ajustes › General).
- **Rutina**: en Ajustes › Rutina cargás lo que hacés por fuera (facultad, gimnasio, médico…) con horario y días. En el detalle de *Horas inactivas* y de cada día, la app te cuenta en qué se fue ese tiempo.

### Novedades de la beta 7
- **Avisos en cola**: no se pisan ni tapan el *Deshacer*, y duran menos. Los avisos automáticos ya no te sacan el foco ni activan teclas sueltas.
- **Próximo pomodoro**: arranca con los minutos del próximo cuadradito fantasma (si faltan 16, 16).
- **Click derecho en un fantasma › marcar a mano** usa su duración y actividad.
- **Estadísticas**: racha grande, *Foco %*, actividades acotadas con selector, y en Mes podés alternar *Calendario* y los últimos 30, 60, 90, 180 o 365 días (botón junto a la actividad; el default se elige en Ajustes).
- **Evolución** con fichas de variación contra el período anterior de igual largo (ver beta 11).
- **Barra de arriba** más simple: el tamaño de los cuadraditos se elige en ⋯ › *Tamaño de los cuadraditos*. Los botones de acercar y alejar la vista siguen en la barra.

### Novedades de la beta 4
- **Estadísticas con detalle**: pasá el mouse por un dato para ver más; hacé click y se abre una ventanita con el detalle (Esc la cierra).
- **Racha**: los comodines que cambies valen desde hoy. Si querés reiniciarla a mano: click en la racha › *Reiniciar racha…*.
- **Seguir sin recreo** suma al mismo pomodoro (uno más largo) y guarda el recreo para tomarlo cuando quieras: botón *Recreo guardado* (solo queda el último que saltaste).
- **Tipo de actividad**: click derecho en una actividad › *Tipo* (Estudio, Trabajo, Lectura, Práctica u otro).
- **Distracciones**: Ajustes › Cronómetro › Distracciones. Avisa con una pantalla roja si abrís Instagram o WhatsApp en pleno pomodoro. Se configura todo: activar, pausar o no, tiempo de gracia y palabras.
- Si la app no abre después de suspender la PC, mirá `arranque.log` en la carpeta de datos.

## Atajos de teclado

| Tecla | Qué hace |
|---|---|
| **Espacio** | Play / pausa |
| **← →** | Día anterior / siguiente |
| **T** | Volver a hoy |
| **G** | Objetivo del día |
| **D** | Anotador del día |
| **L** | Libreta |
| **S** | Estadísticas |
| **M** | Mini reproductor |
| **Ctrl + Z** | Deshacer lo último |
| **Ctrl + Shift + Q** | Me voy (terminar la sesión) |
| **Ctrl + Alt + P** | Pausar o seguir desde cualquier programa |
| **?** | Ver todos los atajos |

## Preguntas frecuentes

**¿Dónde se guardan mis datos?**
En tu compu, en `%APPDATA%\UltimateTracker`. No se suben a ningún lado. La app hace una copia de seguridad todos los días y guarda las últimas 7.

**¿Puedo cargar las horas que estudié antes de usar la app?**
Sí: en **Actividades**, click derecho sobre la materia → **Horas previas…**. Cuentan para el total, los hitos y las etapas.

**Me equivoqué con un pomodoro, ¿lo puedo corregir?**
Sí: click derecho sobre el cuadradito para moverlo a otra actividad, corregir cuánto duró, agregarle una nota o borrarlo. Para mover varios juntos, **Ctrl + click** sobre cada uno y después click derecho. Casi todo se puede deshacer con **Ctrl + Z**.

**No escucho el aviso al terminar un pomodoro.**
En **⋯ → Ajustes → Festejos y sonidos** tocá ▶: te dice por qué salida de audio suena o si falló. También podés dejar prendida la notificación de Windows de respaldo. Si sigue pasando, mandanos el archivo `sonidos.log` de `%APPDATA%\UltimateTracker`.

**¿Hay un tutorial?**
Sí: sale la primera vez y está siempre en **⋯ → Ver tutorial**.

**¿Puede abrirse sola cuando prendo la PC?**
Sí: en **⋯ → Ajustes → Sistema** prendé *Iniciar con Windows* y, si querés, *Saludarme la primera vez que uso la PC en el día* (también al despertarla o desbloquearla). Vienen apagados.

**¿Cómo la desinstalo?**
En **Configuración → Aplicaciones → Aplicaciones instaladas → UltimateTracker**. Te pregunta si querés borrar también tus datos.

![Tema claro](captura-claro.png)

## Comentarios y errores

Es una beta: si algo no anda o se te ocurre una mejora, [abrí un issue](https://github.com/LucaSalviani/UltimateTracker/issues) o escribime.

---

<sub>Hecha en C++ y Qt, nativa para Windows. Si querés compilarla o modificarla, mirá la [guía de desarrollo](DESARROLLO.md).</sub>

- **Novedades (beta 33):** el botón *↺ Reiniciar* está debajo del visor; el uso de apps viene prendido y separa los sitios dentro del navegador (YouTube, Instagram, etc.); la tarjeta *Estudio* muestra hoy, la semana y lo de ayer para superarlo; y «Me voy» solo propone el arranque de mañana de noche (Ajustes › General › *Proponer el arranque de mañana desde las*).

- **Novedades (beta 34):** las pausas largas dejan de inflar las estadísticas: una pausa cuenta como *recreo indebido* hasta 30 minutos (se cambia en Ajustes › General) y el *tiempo muerto* hasta lo que dura «una pausa más larga corta la sesión»; lo que pase de ahí se cuenta como horas inactivas, también en lo ya guardado.

- **Novedades (beta 35):** en Estadísticas › Evolución, los tres gráficos por semana se reemplazaron por uno solo, apilado por día, que muestra a dónde se fue el tiempo (estudio, recreos, recreo indebido, tiempo muerto). Pasá el mouse o hacé click en una barra para ver el detalle de ese día, incluido el tiempo inactivo.

- **Novedades (beta 38):** en el panel del objetivo hay un botón *↺ Repetir el de ayer* que copia y guarda el objetivo del día anterior para el día que estás mirando.

- **Novedades (beta 39):** el informe completo trae el uso de programas (sección en el HTML y `programas.csv`; `dias.csv` suma el programa más usado de cada día); en Estadísticas › Evolución hay una tarjeta «Programas más usados». En el celu, «Repetir el de ayer» en el objetivo y el próximo pomodoro/fantasmas con el resto al final de la cola.

- **Novedades (beta 40):** nueva tarjeta *Objetivo de hoy* (barra de progreso hacia el objetivo del día) y, en Personalizar estadísticas, el botón *Perfiles ▾* para guardar, cargar, actualizar y borrar diseños completos (tarjetas y posiciones de la vista simple y la avanzada).

- **Novedades (beta 41):** en el panel del objetivo, *Guardar* y *Quitar* están arriba; al lado del título hay botones chicos *Anotador* y *Libreta*; «Repetir el de ayer» pasó a un link junto a «CUÁNTO». Además hay un ícono de libreta en la barra y la tecla **D** abren el anotador sin pasar por el objetivo.

- **Novedades (beta 42):** el recreo guardado ya no se acumula: queda solo el del último recreo que saltaste, y se reinicia al tomar uno. El botón dice «Recreo guardado · Xm».

- **Novedades (beta 43):** en el panel del objetivo, *Guardar* y *Quitar* están abajo (donde estaba «Anotador ▸», que se sacó); el anotador y la libreta se abren desde los botones chicos del título.

- **Novedades (beta 44):** el panel del objetivo ya no repite «15 pomodoros · 7h30» arriba de «7h30 de estudio · con recreos»: entra más sin scroll.

- **Novedades (beta 45):** la Libreta es ahora un bloc de notas: el texto ocupa toda la aleta y scrollea sin límite, con una barra de una línea arriba (🔍 buscar, selector de página, ＋ página nueva, ⋯ más) y una barra de formato (negrita, cursiva, subrayado, tachado, color, resaltado, tamaño, viñetas, casillas). La búsqueda (Ctrl+F) recorre todas las páginas y salta al lugar. Recuerda la página y dónde dejaste el cursor.

- **Novedades (beta 46):** la tarjeta *Estudio* muestra también el total de la semana anterior («sem. ant. 12h15 · faltan 3h10») para competir semana a semana. En Estadísticas (Semana y Mes) hay un botón **⇅ Libre / ⇅ Fija**: con *Fija*, el gráfico de horas por día usa la misma escala en todas las semanas (3 h miden lo mismo hoy que la semana pasada) para poder comparar a ojo.

- **Novedades (beta 47):** el botón de escala pasó adentro del gráfico: la pastilla **⇅ Comparar semanas** (o *meses*), a la derecha del título «Horas por día». Prendida (con tilde), todas las semanas usan la misma escala y se ve «barra entera = …».

- **Novedades (beta 48):** la pastilla del gráfico se llama **Cambiar escala** (flechita vertical + texto, sin tilde). Prendida se rellena; apagada es gris. Mismo funcionamiento: con la misma escala, las mismas horas miden lo mismo en todas las semanas.

- **Novedades (beta 49):** el ícono de *Cambiar escala* es ahora una reglita fina.

## Concentración y distracciones (beta 56)
- **Concentración** (Estadísticas › vista avanzada): mide qué tan seguido y cuánto pausás un pomodoro. Menos pausas y más cortas = más puntaje (0–100). Click en la tarjeta: cantidad de pausas, duración promedio y más larga, y en qué parte del pomodoro pausás (principio, mitad o final). También está en el informe completo y en los CSV.
- **Distracciones** (Ajustes › Cronómetro › Distracciones): elegís cuánto tiempo no te vuelve a avisar «Es importante» (10 min por defecto). En el cartel rojo, «Volver al pomodoro» además minimiza la ventana que te distrajo.

## Colección (beta 60)
En Estadísticas, la pestaña **Colección** junta todos tus pomodoros en cajas de cartón de 10 horas. Cada pomodoro se ve con su tamaño (según los minutos) y el color de su actividad. Las cajas llenas van al estante de la derecha.

- **Reproducir:** vuelve a armar todo desde el primer pomodoro. Cuando una caja llega a 10 h se cierra con un sonido y se va al estante. *Detener* corta; *Saltar al final* muestra el resultado.
- El filtro de actividad de arriba también aplica.
