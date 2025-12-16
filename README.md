Monitoreo y riego automático basado en humedad de suelo
Sistema extremo a extremo para monitorear la humedad del suelo de una planta, controlar el riego de manera automática y analizar los datos históricos para apoyar decisiones de operación y optimización del consumo de agua.​

1. Descripción general
Este proyecto implementa un sistema de riego inteligente para una maceta/invernadero que mide humedad de suelo, temperatura ambiente y nivel de luz, y acciona un relé de riego cuando la humedad cae por debajo de umbrales definidos.
Los datos se capturan en tiempo (casi) real desde un ESP8266, se almacenan en una base de datos y luego se analizan para obtener KPIs como promedio de humedad, número de riegos automáticos por día y volumen de agua por ciclo.​

2. Arquitectura del sistema
Flujo lógico:

Origen de datos (Dispositivo IoT)

ESP8266 con sensor de humedad de suelo, sensor de temperatura y sensor de luz.

Actuador: relé que controla la bomba/válvula de agua.

Ingesta

Envío periódico de lecturas y eventos de riego vía HTTP/MQTT a un backend (API / servicio de ingesta).

Frecuencia objetivo: ≥ 1 dato cada 10 s por señal.​

Almacenamiento

Persistencia de lecturas de sensores y eventos de riego en formato tabular (CSV / base de datos).

Cada registro incluye timestamp, id del dispositivo y variables medidas para asegurar trazabilidad.​

Procesamiento y análisis

Scripts/notebooks de Python para limpieza, EDA, cálculo de KPIs y generación de gráficos (series de tiempo, histogramas, correlaciones).

Consumo / Dashboard

Dashboard (Power BI / Grafana / equivalente) con vistas de:

Tiempo real / near real: últimas lecturas de sensores.

Histórico: agregaciones diarias/semanales de humedad, riegos y volumen estimado de agua.​

3. Estructura del repositorio
```text
.
├── ingesta/
│   ├── firmware/        # Código del ESP8266 para lectura de sensores y envío de datos
│   └── api/             # Servicio de ingesta (endpoints HTTP/MQTT, colas, etc.)
├── procesamiento/
│   ├── notebooks/       # Notebooks de EDA y análisis
│   └── scripts/         # Scripts .py para procesamiento batch (KPIs, gráficos)
├── dashboard/
│   └── <archivo_dashboard>  # Export/plantilla del dashboard (PBIX, JSON, etc.)
├── docs/
│   ├── proyecto-final.pdf   # Documento técnico del informe
│   └── diagramas/           # Diagramas de arquitectura y diccionario de datos
└── README.md                # Este archivo
```
4. Instalación y ejecución

4.1 Requisitos
Docker y Docker Compose instalados (opcional pero recomendado).

Python 3.10+ con pip para ejecutar scripts de análisis.

Herramienta del dashboard (Power BI Desktop / Grafana / Superset, según corresponda).​


4.2 Ejecutar ingesta desde el dispositivo
Cargar el firmware del ESP8266 desde ingesta/firmware/ usando Arduino IDE / PlatformIO.

Configurar SSID y contraseña WiFi, así como la URL o topic del broker.

Encender el dispositivo; comenzará a enviar lecturas y registrar eventos de riego (manual y automático).

4.3 Procesar datos y calcular KPIs
Con Python:

```bash
cd procesamiento/scripts
pip install -r requirements.txt
python calcular_kpis.py
```
Este script:

Limpia y une los CSV de sensores y eventos de riego.

Calcula KPIs principales:

Promedio de humedad de suelo vs rango de referencia.

Número de eventos de riego automáticos por día.

Volumen de agua estimado por ciclo de riego (usando un caudal entre 240 y 600 L/h).

Genera gráficos (series de tiempo, histogramas, correlación, etc.) y los guarda en procesamiento/output/.

5. Uso del dashboard
Abrir el archivo de dashboard en dashboard/ con la herramienta correspondiente.

Configurar la conexión a la base de datos o a los CSV generados en procesamiento/output/.

Vistas principales:

Tiempo real: últimas lecturas de humedad, temperatura y luz, estado del relé y alertas de riego.

Histórico: evolución diaria de la humedad, conteo de riegos automáticos por día, volumen de agua consumido, y KPIs agregados.

Alertas visuales muestran casos de humedad fuera del rango objetivo o número de riegos anómalos por día.​

6. Datos de ejemplo y pruebas
En docs/datasets/ se incluyen CSV de ejemplo anonimizados para reproducir el análisis sin hardware:

humedad_suelo.csv

temperatura_ambiente.csv

nivel_luz.csv

eventos_riego.csv

estado_rele.csv

También se documentan casos de prueba, errores simulados (pérdida de conexión, lecturas atípicas) y capturas de logs/alertas para evidenciar el comportamiento del sistema bajo distintas condiciones.​