# SJK001 · Proyectos con JdeRobot Robotics Academy

Repositorio de la asignatura, dividido en un proyecto por carpeta. Todos usan el mismo contenedor de **Unibotics / Robotics Academy** (`jderobot/robotics-backend`: ROS 2 Humble + Gazebo Harmonic), pero cada uno tiene su propio código, documentación, pruebas, registros y `.gitignore`.

| Proyecto | Ejercicio | Estado | Lenguaje |
|---|---|---|---|
| [`proyectos/01_follow_line_pid`](proyectos/01_follow_line_pid/README.md) | Follow Line (F1): PID con mirada adelantada, optimizador y barridos | **Cerrado**: 5.29 s de mediana, 63 de 65 vueltas (97 %) | Python |
| [`proyectos/02_rescue_people`](proyectos/02_rescue_people/README.md) | Rescue People (dron): búsqueda, reconocimiento facial y vuelta al barco | **En planificación**: ver su [`docs/PLAN.md`](proyectos/02_rescue_people/docs/PLAN.md) | C++ · ROS 2 · OpenCV |

## Estructura

```
SJK001/
├── README.md              este índice
├── .gitignore             reglas comunes (Python, logs/, build de colcon)
├── comun/
│   └── robotics.sh        arranca o para el contenedor compartido
└── proyectos/
    ├── 01_follow_line_pid/    src/ tools/ tests/ docs/ logs/ …  (autocontenido)
    └── 02_rescue_people/      ros2_ws/ tools/ docs/ datos/ logs/
```

Cada proyecto es **autocontenido**: sus scripts usan rutas relativas a su propia carpeta, así que se ejecutan desde ella (`cd proyectos/<nombre>`). Para añadir un proyecto nuevo, crea `proyectos/NN_nombre/` con su `README.md`, `docs/PLAN.md` y `.gitignore`, y añade una fila a la tabla.

## Entorno común

```bash
comun/robotics.sh          # arranca el contenedor "robotics" con GPU (si no está ya en marcha)
comun/robotics.sh stop     # lo para
```

Después se abre el ejercicio en unibotics.org eligiendo **simulador local**: la web se conecta al contenedor por el puerto 7163. Los scripts de cada proyecto entran en el contenedor con `docker exec robotics …`.
