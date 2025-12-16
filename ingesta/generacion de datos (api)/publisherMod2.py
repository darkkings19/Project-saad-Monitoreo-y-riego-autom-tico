import paho.mqtt.client as mqtt
import json
import random
import time
from datetime import datetime, timedelta

# ====== CORRECCIÓN 1: CONFIGURACIÓN DE RED ======
# Si tienes Mosquitto corriendo en tu máquina, usa "127.0.0.1" en vez de "localhost" para evitar problemas de IPv6.
# Si NO tienes un broker local, usa "broker.hivemq.com" para probar.
BROKER = "localhost" 
PORT = 1883
TOPIC = "sensor/datos"
DEVICE_ID = "ESP8266_01"

# ====== CORRECCIÓN 2: VERSIÓN DE API (PAHO 2.0+) ======
# Se especifica VERSION2 para eliminar el DeprecationWarning
client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)

try:
    client.connect(BROKER, PORT, 60)
except Exception as e:
    print(f"Error CRÍTICO conectando al broker {BROKER}: {e}")
    print("Sugerencia: Si no tienes un servidor MQTT instalado, cambia BROKER = 'broker.hivemq.com'")
    exit(1)

# ====== ESTADO DEL SISTEMA (SIMULACIÓN FÍSICA) ======
class PlantSystemState:
    def __init__(self):
        self.humedad = 60.0
        self.temperatura = 22.0
        self.luz = 400.0
        self.riego_activo = False
        self.inicio_riego = None 

    def actualizar_fisica(self):
        # 1. Temperatura
        cambio_temp = random.uniform(-1.0, 1.0) 
        self.temperatura += cambio_temp
        self.temperatura = max(10, min(35, self.temperatura))

        # 2. Luz
        self.luz += random.uniform(-50, 50)
        self.luz = max(0, min(1000, self.luz))

        # 3. Humedad
        if self.riego_activo:
            self.humedad += random.uniform(10.0, 15.0)
        else:
            factor_evaporacion = 0.5 + (self.temperatura / 50)
            self.humedad -= random.uniform(0.5, factor_evaporacion)

        self.humedad = max(0, min(100, self.humedad))

    def gestionar_automatizacion(self, tiempo_actual):
        event = None
        if not self.riego_activo and self.humedad < 30:
            self.riego_activo = True
            self.inicio_riego = tiempo_actual
            print(f"  [{tiempo_actual.strftime('%H:%M')}] Riego INICIADO (Humedad: {self.humedad:.1f}%)")

        elif self.riego_activo and self.humedad > 80:
            fin_riego = tiempo_actual
            duracion_segundos = (fin_riego - self.inicio_riego).total_seconds()
            duracion_minutos = duracion_segundos / 60
            
            event = {
                "coleccion": "eventos_riego",
                "id": DEVICE_ID,
                "inicio": self.inicio_riego.isoformat() + "Z",
                "fin": fin_riego.isoformat() + "Z",
                "duracion_segundos": duracion_segundos,
                "duracion_texto": f"{int(duracion_minutos)} minutos",
                "motivo": "automático",
                "humedad_pre": 29.0, 
                "humedad_post": round(self.humedad, 2)
            }
            self.riego_activo = False
            self.inicio_riego = None
            print(f"  [{tiempo_actual.strftime('%H:%M')}] Riego FINALIZADO. Duración: {int(duracion_minutos)} min.")
        
        return event

sistema = PlantSystemState()

# ====== GENERADORES ======
def generar_humedad_suelo(tiempo):
    return {"coleccion": "humedad_suelo", "id": DEVICE_ID, "timestamp": tiempo.isoformat() + "Z", "humedad": round(sistema.humedad, 2)}

def generar_temperatura_ambiente(tiempo):
    return {"coleccion": "temperatura_ambiente", "id": DEVICE_ID, "timestamp": tiempo.isoformat() + "Z", "temperatura": round(sistema.temperatura, 2)}

def generar_nivel_luz(tiempo):
    return {"coleccion": "nivel_luz", "id": DEVICE_ID, "timestamp": tiempo.isoformat() + "Z", "luz": round(sistema.luz, 2)}

def generar_estado_rele(tiempo):
    return {"coleccion": "estado_rele", "id": DEVICE_ID, "timestamp": tiempo.isoformat() + "Z", "estado": "ON" if sistema.riego_activo else "OFF", "duracion": 0}

# ====== BUCLE ======
tiempo_simulado = datetime.utcnow()

try:
    print(f"Conectado a {BROKER}. Iniciando simulación acelerada...")
    while True:
        tiempo_simulado += timedelta(minutes=10)
        sistema.actualizar_fisica()
        evento_riego = sistema.gestionar_automatizacion(tiempo_simulado)

        mensajes = [
            generar_humedad_suelo(tiempo_simulado),
            generar_temperatura_ambiente(tiempo_simulado),
            generar_nivel_luz(tiempo_simulado),
            generar_estado_rele(tiempo_simulado)
        ]
        if evento_riego: mensajes.append(evento_riego)

        for m in mensajes:
            client.publish(TOPIC, json.dumps(m))
        
        print(f"[{tiempo_simulado.strftime('%H:%M')}] Tx Datos -> Hum: {sistema.humedad:.1f}%")
        time.sleep(1)

except KeyboardInterrupt:
    print("\nDetenido.")
    client.disconnect()
