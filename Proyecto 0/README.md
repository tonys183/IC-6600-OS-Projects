# IC-6600-S.O-Proyecto0

## Descripción del Proyecto
El presente proyecto consiste en una simulación computacional de un puente de un solo carril que conecta un sector Este con un sector Oeste. Debido a la estrechez del puente, el tránsito solo puede fluir en una dirección a la vez. El objetivo principal es administrar el flujo vehicular mediante diferentes estrategias, maximizando la utilización del puente, minimizando los tiempos de espera, garantizando prioridad a los vehículos de emergencia y evitando bloqueos mutuos (deadlocks).

Esta simulación representa un problema clásico de Sistemas Operativos, donde cada entidad (vehículos, oficiales, semáforos) se implementa como un hilo de ejecución (thread). El puente actúa como un recurso compartido que requiere sincronización estricta.

## Estrategias de Administración
El sistema implementa cuatro modalidades para el control del tráfico:

1. **Modo FIFO ("Carnage"):** Un vehículo ingresa al puente si este se encuentra vacío o si el flujo actual se dirige en su misma dirección.
2. **Semáforos:** Se utilizan semáforos coordinados en ambas entradas. Se alterna el paso mediante tiempos predefinidos para luces verdes y rojas en cada sentido.
3. **Oficiales de Tránsito:** Se permite el paso de una cantidad específica de vehículos consecutivos ($K_1$) en un sentido y luego otra cantidad ($K_2$) en el opuesto. Si no hay vehículos en espera en el sentido actual, el paso se cede inmediatamente al lado contrario.
4. **Prioridad para Ambulancias:** Regla transversal a todas las modalidades. Si el primer vehículo en espera es una ambulancia, se le otorga paso prioritario lo antes posible.

## Especificaciones Técnicas
- **Lenguaje de Programación:** C.
- **Entorno de Ejecución:** Linux estándar.
- **Biblioteca de Concurrencia:** Pthreads (POSIX).
- **Sincronización:** Uso de mutexes y arreglos de semáforos para la gestión de hilos.
- **Comportamiento del Sistema:** 
  - Los vehículos se generan siguiendo una distribución exponencial.
  - Las velocidades de cada automóvil y la aparición de ambulancias se asignan de forma aleatoria dentro de rangos establecidos.
  - Se imprimen mensajes en consola de forma continua para detallar los eventos de la simulación.

## Configuración
El programa requiere la lectura de parámetros iniciales desde un archivo de configuración. Todos los parámetros, con excepción de la longitud del puente, se definen de manera independiente para cada sentido del tránsito. El archivo debe incluir:
- Longitud del puente.
- Media de la distribución exponencial para los tiempos entre llegadas.
- Velocidad promedio de los automóviles.
- Rango inferior y superior de velocidades.
- Valores $K_i$ para la estrategia de oficiales.
- Duración de la luz verde del semáforo.
