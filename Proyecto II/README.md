# Tabla Hash Distribuida (DHT): Chord y su extensión a Kademlia

**Tercer Proyecto Programado · TEC · Escuela de Computación**

Eddy Ramírez  
Principios de Sistemas Operativos  
II Semestre 2026

[Especificación original en PDF](Especificaci%C3%B3n.pdf)

## 1 Motivación

Este proyecto introduce al estudiante en los problemas que aparecen cuando el estado de un sistema ya no cabe en un solo proceso ni en un solo computador. A diferencia del cliente–servidor tradicional, aquí no existe un nodo que conozca la respuesta: cada nodo conoce apenas una fracción del sistema y, aun así, el conjunto debe responder correctamente y repararse solo. En concreto, se trabajan los siguientes problemas:

- Enrutamiento distribuido y búsqueda en $O(\log N)$ saltos.
- *Hashing* consistente y reparto de claves entre nodos.
- Ausencia de coordinador: igualdad de nodos y estado parcial.
- Auto-reparación ante ingreso, salida y caída de nodos.
- Replicación y disponibilidad de datos.
- Protocolos de comunicación sobre *sockets* TCP.
- Medición de sistemas distribuidos: métricas, cotas y experimentos.

## 2 Objetivos Formativos

### 2.1 Objetivo(s) del curso que respalda el proyecto

1. Proporcionar una comprensión sólida de la teoría y práctica básica de los Sistemas Operativos (objetivo principal).
2. Valorar implementaciones modernas de Sistemas Operativos.
3. Dar un criterio con respecto a las diferentes soluciones que se pueden dar ante los problemas de los Sistemas Operativos.
4. Utilizar los criterios aprendidos para encontrar las mejores soluciones a problemas similares de programación.

### 2.2 Resultados de aprendizaje del proyecto

Al finalizar, el estudiante deberá ser capaz de:

- Explicar por qué una DHT ofrece búsqueda en $O(\log N)$ sin un índice central.
- Implementar un anillo de *hashing* consistente con sucesor, predecesor y tabla de dedos.
- Diseñar el protocolo de mensajes necesario para unirse a la red, estabilizar y atender consultas.
- Sostener la disponibilidad de las claves mediante replicación en los $k$ sucesores.
- Justificar con datos propios el comportamiento del sistema ante una caída masiva de nodos.

## 3 Especificación del proyecto

El proyecto consiste en construir una **red P2P de nodos iguales** que mantenga un espacio de claves distribuidas y permita almacenar y recuperar valores por clave, sin ningún servidor central. Cada estudiante implementará el protocolo *Chord* y, opcionalmente, lo extenderá a *Kademlia* para comparar ambas propuestas.

> **Regla de oro del diseño**
>
> Ningún nodo puede tener una vista completa de la red ni actuar como autoridad. Todo nodo debe poder responder una consulta, aceptar a un nuevo miembro y desaparecer sin aviso, y la red debe seguir funcionando.

> **Idea central**
>
> El identificador de una clave determina, por aritmética modular, cuál nodo es su responsable. Enrutar es entonces acercarse al responsable usando los dedos de la tabla, no preguntarle a nadie por una lista de nodos.

### 3.1 Modelo del sistema

- Se ejecutan $N$ procesos independientes (`./nodo`), preferiblemente uno por contenedor. Todos son idénticos: no hay roles de servidor y cliente.
- El espacio de identificadores es un anillo de $m$ bits, con $m \geq 8$ y $N$ hasta $2^m$. El identificador de un nodo se obtiene como `id = hash(IP:puerto)`; el de una clave, como `hash(clave)`.
- La comunicación es por *sockets* TCP con un protocolo de mensajes propio y documentado (sección 3.6).
- Toda la interacción con el usuario es por consola. La red no requiere archivos de configuración: un nodo que arranca solo se convierte en el primer miembro de un anillo nuevo.

> **Restricciones**
>
> - No se permite un nodo coordinador, un *tracker*, ni una tabla global de nodos compartida entre procesos.
> - No se permite usar una biblioteca de DHT ya existente. El anillo, la tabla de dedos y el protocolo son de elaboración propia.
> - El sistema debe correr en Linux estándar, sin dependencias exóticas, y soportar al menos $N = 16$ nodos simultáneos en una sola máquina.
> - Toda decisión de diseño debe quedar registrada en la documentación, con su justificación.

### 3.2 El anillo de identificadores

Los identificadores se ordenan en un círculo módulo $2^m$. Para un nodo $n$ se define:

- **sucesor** = $\operatorname{succ}(n)$: el primer nodo que aparece al avanzar en sentido horario desde $n$.
- **predecesor** = $\operatorname{pred}(n)$: el último nodo antes de $n$.
- **responsable de una clave** $k$: $\operatorname{succ}(k)$, es decir, el nodo activo cuyo identificador es el primero mayor o igual que $k$ (con aritmética modular).

Esta asignación es la propiedad de *hashing* consistente: cuando un nodo entra o sale, solo se mueven las claves del tramo adyacente y no se reubica el resto del espacio.

![Anillo de identificadores con los nodos 0, 1, 3, 5, 8, 10, 12 y 14, los cuatro dedos del nodo 0 y la clave k=11.](docs/anillo-chord.png)

**Figura 1:** Nodo 0 con sus cuatro dedos, y la clave 11 almacenada en su sucesor, el nodo 12.

En la figura 1 se observa la idea completa: el nodo 0 no conoce a todos los nodos, pero sus cuatro dedos cubren el anillo a distancias 1, 2, 4 y 8, de modo que cualquier destino queda a un salto de algún dedo.

### 3.3 Tabla de dedos

Cada nodo mantiene una tabla de $m$ entradas. La entrada $k$ apunta a un nodo cada vez más lejano:

$$
\operatorname{dedo}[k] = \operatorname{succ}\bigl((n + 2^{k-1}) \bmod 2^m\bigr), \quad k = 1, \ldots, m
$$

La búsqueda de la clave $x$ procede así: si $x$ cae entre $n$ y $\operatorname{succ}(n)$, el responsable es $\operatorname{succ}(n)$; en caso contrario se reenvía la consulta al dedo más lejano que no sobrepase $x$, y se repite. Cada salto reduce a la mitad, como mínimo, la distancia restante, de ahí la cota de $O(\log N)$ saltos.

> **Requisito verificable**
>
> La implementación debe mantener la tabla de dedos completa y actualizada mediante corrección periódica (`fix_fingers`), no mediante un cálculo único al arrancar. Una tabla congelada degrada la búsqueda a $O(N)$ y se califica como tal.

### 3.4 Ingreso, salida y estabilización

Un nodo nuevo $n$ se une conociendo un nodo existente $n'$:

1. $n$ solicita a $n'$ que resuelva $\operatorname{succ}(n)$ y fija ese nodo como su sucesor.
2. $n$ inicializa su tabla de dedos a partir de $n'$ y avisa a su sucesor de su llegada.
3. Un hilo periódico de estabilización ejecuta `stabilize`: pregunta a su sucesor por el predecesor de éste y adopta un candidato mejor si lo hay, luego notifica su presencia.
4. Un hilo de respaldo comprueba con `ping` que el sucesor siga vivo; si no responde, adopta como sucesor al siguiente nodo vivo de la tabla y vuelve a estabilizar.
5. Una salida ordenada (`leave`) transfiere previamente las claves que el nodo custodia a su sucesor.

La corrección no puede depender de la simultaneidad ni del orden de llegada de los mensajes: el sistema debe converger también cuando dos nodos se unen a la vez, cuando un nodo cae durante la estabilización y cuando el anillo queda partido de forma transitoria.

### 3.5 Almacenamiento y replicación

La operación `put(clave, valor)` localiza al responsable y guarda el par en él; `get(clave)` devuelve el valor o un error explícito si la clave no existe.

Cada par se replica en los $k$ sucesores del responsable ($k = 3$ por omisión, configurable). La replicación debe ser *activa*: cuando un nodo detecta que su predecesor cambió, envía a su nuevo sucesor las réplicas que le corresponden, y cuando un nodo muere, el nodo que lo sucede asume sus claves. El sistema debe informar en consola cuántas réplicas mantiene y en qué nodos.

> **Lo que se evalúa**
>
> No basta con guardar tres copias: se evalúa que una consulta siga respondiendo después de que el responsable original desaparezca, y que el sistema vuelva a $k$ réplicas por clave sin intervención manual.

### 3.6 Protocolo de mensajes

El protocolo debe documentarse con su formato exacto (por ejemplo, un objeto JSON por línea o un encabezado binario con longitud). Como mínimo debe cubrir los siguientes mensajes, aunque el equipo puede ampliarlos:

| Mensaje | Propósito |
| --- | --- |
| `JOIN` | solicitar ingreso por medio de otro nodo |
| `FIND_SUCC` | resolver el sucesor de un identificador |
| `NOTIFY` | informar de la propia presencia |
| `PING/PONG` | verificar que un nodo sigue vivo |
| `PUT`, `REPLICATE` | almacenar o replicar un par clave–valor |
| `GET`, `VALUE` | recuperar el valor de una clave |
| `TRANSFER` | ceder claves al entrar o al salir |

Cada mensaje debe incluir identificador de origen, tipo y el cuerpo propio de la operación, y debe manejar tiempos de espera y reintentos sin bloquear el nodo.

### 3.7 Interfaz de consola

El nodo presenta un menú mínimo, suficiente para operar y para la demostración:

- `join <ip> <puerto>`: unirse a un anillo existente a través de ese nodo.
- `put <clave> <valor>`: almacenar un valor.
- `get <clave>`: recuperar un valor, indicando el nodo que lo entregó y los saltos usados.
- `status`: mostrar identificador, sucesor, predecesor, número de dedos válidos y cantidad de claves custodiadas.
- `fingers`: imprimir la tabla de dedos completa.
- `leave`: salir del anillo cediendo las claves.

### 3.8 Métricas y experimentos

El proyecto se evalúa también por lo que el equipo logra demostrar con datos. Se exigen, como mínimo, tres experimentos con sus gráficas:

- **Saltos por búsqueda frente a la cota.** Para $N \in \{8, 16, 32, 64, 128\}$, medir el promedio de saltos de al menos 500 búsquedas de claves aleatorias y contrastarlo con $\log_2 N$. Se espera una curva de pendiente cercana a la teórica.
- **Convergencia tras caída masiva.** Derribar el 30 % de los nodos de forma simultánea y registrar, en función del tiempo, la fracción de búsquedas exitosas y el número de entradas inválidas en las tablas de dedos. Reportar el tiempo hasta recuperar el 100 % de éxito.
- **Disponibilidad con replicación.** Repetir el mismo escenario con $k = 1$ y $k = 3$ y comparar la fracción de claves recuperables. Discutir el costo en almacenamiento y en mensajes.

Los datos crudos deben entregarse junto con las gráficas, de modo que cualquier resultado pueda reproducirse.

### 3.9 Extensión: Kademlia con métrica XOR

Como trabajo adicional, el equipo puede implementar una segunda DHT basada en Kademlia y compararla con Chord:

- Distancia definida como $d(x, y) = x \oplus y$, con orden por prefijo común: la tabla se organiza en $m$ *k-buckets* de hasta $k$ contactos.
- Búsqueda iterativa con $\alpha$ consultas en paralelo en lugar de enrutamiento recursivo.
- Comparación obligatoria: saltos por búsqueda, mensajes totales, tolerancia a fallos y facilidad de implementación.

> **Sobre la extensión**
>
> La extensión no reemplaza los requisitos anteriores: si el anillo Chord no funciona, la comparación no puede presentarse. Se califica como puntaje adicional según la sección 5.

## 4 Hitos de entrega

El avance se revisa en citas; cada hito debe estar demostrable en pantalla, no solo descrito.

| Hito | Contenido | Sem. |
| --- | --- | --- |
| H1 | Anillo de un nodo: `put/get` local | 1–2 |
| H2 | `join` de $N \geq 8$ nodos y `status` correcto | 2–3 |
| H3 | `lookup` con tabla de dedos y corrección periódica | 3–4 |
| H4 | Replicación en $k$ sucesores y `leave` ordenado | 4–5 |
| H5 | Caída del 30 %, auto-reparación y gráficas | 5–6 |

## 5 Rúbrica

El proyecto tiene dos rúbricas: la nota del programa ($np$) y la nota de la documentación ($nd$). La nota final es el promedio geométrico de ambas:

$$
N = \sqrt{np \times nd}
$$

| Producto esperado | Porcentaje |
| --- | ---: |
| Protocolo y consola | 10 % |
| Anillo e *hashing* consistente | 10 % |
| Tabla de dedos y `lookup` | 25 % |
| `join` y estabilización | 20 % |
| `put/get` con replicación en $k$ sucesores | 15 % |
| Tolerancia a fallos y auto-reparación | 15 % |
| Métricas y experimentos | 5 % |
| **TOTAL** | **100 %** |

La extensión con Kademlia otorga hasta 10 puntos porcentuales adicionales sobre $np$, sin superar el 100 %.

Para la rúbrica de la documentación se exige que esté escrita en LaTeX; si no se cumple esta premisa, se otorgará un cero.

| Producto esperado | Porcentaje |
| --- | ---: |
| Portada | 5 % |
| Introducción | 5 % |
| Marco teórico | 15 % |
| Descripción de la solución | 40 % |
| Conclusiones | 15 % |
| Descripción de la experiencia | 15 % |
| Aprendizajes (personal) | 5 % |
| **TOTAL** | **100 %** |

## 6 Estimación de tiempo

- El proyecto puede ser realizado en grupos de a lo sumo 3 personas.
- Fecha de entrega: **24 de noviembre de 2026**, contra citas de revisión.
- Se estiman seis semanas de trabajo; el hito H3 debe estar funcionando al finalizar la cuarta.
- Todos los miembros del equipo deben ser capaces de explicar todos los módulos del proyecto.

## 7 Aspectos Generales

- Formato de entrega: PDF y código al correo `edramirez@itcr.ac.cr`.
- Se asignarán citas de revisión, pero el programa debe correr en la computadora del profesor (Linux estándar); parte de la revisión puede realizarse con los estudiantes mostrando pantalla.
- Formato del asunto: `IC-6600 Proyecto 3 [Nombres de los integrantes]`.
- El código debe compilar y ejecutarse con un procedimiento documentado; un proyecto que no arranca en la máquina del profesor se califica con la rúbrica que el avance demuestre.
- Penalizaciones: si no se entrega en la fecha y hora acordada, se pierde el curso.

## Referencias

- I. Stoica, R. Morris, D. Karger, M. F. Kaashoek y H. Balakrishnan. *Chord: A Scalable Peer-to-peer Lookup Service for Internet Applications*. SIGCOMM, 2001.
- P. Maymounkov y D. Mazières. *Kademlia: A Peer-to-peer Information System Based on the XOR Metric*. IPTPS, 2002.
- D. Karger, E. Lehman, T. Leighton, M. Levine, D. Lewin y R. Panigrahy. *Consistent Hashing and Random Trees*. STOC, 1997.
