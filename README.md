# Mínima perturbación en la asignación de profesores y horarios

Este programa incorpora grupos nuevos a una programación universitaria ya publicada. Utiliza programación entera binaria y [HiGHS](https://github.com/ERGO-Code/HiGHS) para encontrar una asignación factible con el menor número total de cambios.

Cada grupo original aporta un punto si cambia de profesor y otro si cambia de horario. Los grupos nuevos deben asignarse y consumen recursos, pero su costo es cero. En el [ejemplo incluido](datos/prueba/) se incorpora un noveno grupo con **dos cambios de profesor y ningún cambio de horario**.

## 1. Compilar y ejecutar el ejemplo

El entorno de referencia es Ubuntu con g++ 15.2.0, C++23 y HiGHS 1.16.1. Se necesitan las cabeceras de C++ de HiGHS y la biblioteca `libhighs`.

Desde la carpeta que contiene `main.cpp`, ejecuta

```bash
g++ main.cpp instancia.cpp modelo.cpp salida.cpp -o horarios \
    -O3 -std=c++23 -I/usr/local/include/highs -L/usr/local/lib -lhighs

./horarios datos/prueba --horarios 5
```

Si instalaste HiGHS en otra ubicación, ajusta `-I` al directorio que contiene `Highs.h` y `HConfig.h`, y `-L` al directorio de la biblioteca. Si el sistema no encuentra `libhighs.so` al ejecutar, comprueba que el directorio de la biblioteca compartida esté en la ruta de búsqueda del sistema.

**Usa `--horarios 5` para reproducir el ejemplo.** Los cinco horarios corresponden a los bloques de lunes, miércoles y viernes entre las 7:00 y las 14:30. Solo los cuatro primeros están ocupados al inicio. El quinto permite abrir otro grupo de Programación Estructurada.

### Resultado esperado

| Indicador | Valor |
|---|---:|
| Grupos originales | 8 |
| Grupos nuevos | 1 |
| Variables binarias | 110 |
| Restricciones lineales antes del preprocesamiento | 49 |
| Coeficientes no nulos | 440 |
| Cota inferior | 2 |
| Cambios de profesor | 2 |
| Cambios de horario | 0 |
| Perturbación óptima | **2** |

La terminal debe indicar `Óptimo probado`. Los tiempos y las parejas concretas de profesor y horario pueden variar entre ejecuciones con distintas configuraciones. Hay varias asignaciones óptimas.

### Por qué son necesarios dos cambios

Programación Estructurada y Algoritmos y Estructuras de Datos suman cinco grupos al incorporar la nueva oferta. Ana y Bruno pueden impartir cuatro entre ambos. Carla debe recibir al menos un grupo de Algoritmos y, como ya alcanzó su carga máxima, debe ceder uno de los suyos.

Una solución óptima conserva todos los horarios originales y realiza las siguientes asignaciones. Los demás grupos quedan como estaban.

| UEA | Grupo | Profesor anterior | Profesor final | Horario | Costo |
|---|---:|---|---|---:|---:|
| Algoritmos y Estructuras de Datos | 2 | Bruno | Carla | 3 | 1 |
| Investigación de Operaciones I | 1 | Carla | Diego | 3 | 1 |
| Programación Estructurada | 3 | Grupo nuevo | Bruno | 5 | 0 |

## 2. Guardar los resultados

Para limitar la resolución a 60 segundos y guardar los CSV, elige una carpeta de salida nueva o vacía.

```bash
./horarios datos/prueba --horarios 5 --limite 60 --salida resultados/ejemplo
```

| Argumento | Uso |
|---|---|
| `CARPETA` | Primer argumento obligatorio. Contiene los seis CSV de entrada. |
| `--horarios N` | Habilita los primeros N horarios del catálogo. Admite de 1 a 20 y usa 20 por defecto. |
| `--limite S` | Tiempo de resolución en segundos. Admite decimales y cero. Sin esta opción se ejecuta sin límite. |
| `--salida CARPETA` | Guarda los resultados. Si se omite, se muestran únicamente en la terminal. |
| `--help` | Muestra la ayuda al ejecutar `./horarios --help`. |

`Resultados.csv` registra el estado de HiGHS, las dimensiones del modelo, los cambios, el costo total, la cota inferior disponible y los tiempos de construcción y resolución en segundos. El programa utiliza un hilo y semilla 0. La lectura de datos y la validación quedan fuera de ambos tiempos.

| Estado | Interpretación |
|---|---|
| `Optimo` | HiGHS certificó el mínimo y el programa validó la asignación. |
| `Infactible` | Se demostró que no es posible asignar todos los grupos. |
| `LimiteConSolucion` | Se encontró una asignación factible sin demostrar su optimalidad dentro del tiempo disponible. |
| `LimiteSinSolucion` | El tiempo terminó sin determinar la factibilidad. |

Solo con estado `Optimo` se exporta la programación completa. La carpeta contendrá el informe, los cuatro catálogos originales y tres archivos adicionales.

- `AsignacionInicial.csv` reúne todos los grupos con su asignación óptima.
- `GruposNuevos.csv` contiene solo la cabecera, listo para otra solicitud.
- `Cambios.csv` detalla los grupos originales modificados y el costo de cada cambio.

El código de salida 0 indica una ejecución válida. Para conocer el resultado de la optimización consulta el estado. El código 1 indica un error y el 2 indica que falta la carpeta de entrada.

## 3. Probar otros escenarios

Para comparar solicitudes conservando la misma programación inicial, copia el ejemplo y modifica únicamente `GruposNuevos.csv` en la copia.

```bash
mkdir datos/variante && cp datos/prueba/*.csv datos/variante/
```

El archivo debe conservar la cabecera `clave_uea,cantidad`. Con los cinco horarios del ejemplo, se pueden contrastar tres casos.

| Filas después de la cabecera | Resultado esperado | Motivo |
|---|---|---|
| Ninguna | Óptimo 0 | La programación inicial ya es factible. |
| `1151038,1` | Óptimo 2 | Se incorpora un grupo adicional. |
| `1151038,2` | Infactible | Seis grupos requieren el aula de cómputo y solo hay cinco horarios. |

Después de editar la copia, ejecuta

```bash
./horarios datos/variante --horarios 5
```

Para simular una inscripción posterior, también puedes usar como entrada una carpeta exportada con óptimo probado. Si conservas vacía la nueva solicitud, el siguiente comando debe reconocer nueve grupos originales, cero nuevos y perturbación cero.

```bash
./horarios resultados/ejemplo --horarios 5
```

## 4. Preparar una instancia propia

Usa archivos CSV en UTF-8, separados por comas, con un registro por línea. Conserva las cabeceras y el orden de columnas de los ejemplos. Si un nombre incluye una coma, escríbelo entre comillas dobles. Para incluir una comilla dentro del nombre, duplícala.

| Archivo de ejemplo | Cabecera exacta |
|---|---|
| [Profesores.csv](datos/prueba/Profesores.csv) | `numero_economico,nombre,carga_maxima` |
| [UEA.csv](datos/prueba/UEA.csv) | `clave_uea,nombre,patron_semanal,tipo_aula` |
| [ProfesoresUEA.csv](datos/prueba/ProfesoresUEA.csv) | `numero_economico,clave_uea` |
| [Aulas.csv](datos/prueba/Aulas.csv) | `tipo_aula,cantidad` |
| [AsignacionInicial.csv](datos/prueba/AsignacionInicial.csv) | `clave_uea,grupo,numero_economico,horario` |
| [GruposNuevos.csv](datos/prueba/GruposNuevos.csv) | `clave_uea,cantidad` |

### Identificadores y grupos

Una UEA es una unidad de enseñanza-aprendizaje. La pareja `(clave_uea, grupo)` identifica cada oferta de una UEA. Los números de grupo empiezan en 1 y se pueden reutilizar en distintas UEA. Las claves de UEA y los números económicos son enteros decimales sin signo de 64 bits. Los ceros iniciales carecen de significado.

Cada fila de `ProfesoresUEA.csv` habilita a un profesor para impartir cualquier grupo de esa UEA. Un profesor puede impartir varios grupos de la misma UEA siempre que respete su carga máxima y sus horarios sean distintos.

Cada UEA puede aparecer una sola vez en `GruposNuevos.csv`. Si ya existen los grupos 1 y 4 de una UEA y se solicitan dos más, se generan los grupos 5 y 6. Cuando una UEA aún no tiene grupos, la numeración comienza en 1.

### Horarios y aulas

Cada grupo utiliza un único patrón semanal. La jornada se divide en diez franjas de 90 minutos entre las 7:00 y las 22:00.

| Patrón | Días | Horarios del catálogo |
|---|---|---|
| `LMV` | Lunes, miércoles y viernes | 1 a 10 |
| `MJ` | Martes y jueves | 11 a 20 |

Todos los grupos de una UEA comparten el patrón semanal y el tipo de aula. Con `--horarios 5` solo se habilitan cinco horarios LMV. Para usar ambos patrones completos, omite esa opción o indica `--horarios 20`.

El número de aulas disponibles de cada tipo es constante en todos los horarios. La carga docente se mide en grupos. El programa comprueba la factibilidad de la asignación inicial antes de incorporar los grupos nuevos. Si detecta datos inconsistentes, informa del error en la terminal.

Los datos del ejemplo son ilustrativos. Los números económicos son ficticios.
