import json
import paho.mqtt.client as mqtt
from google.cloud import firestore
from datetime import datetime

# Inicializar conexión con Firestore
db = firestore.Client(database="saadproyect")

# === Catálogo de validación ===
CATALOGO = {
    "humedad_suelo": {
        "id": str,
        "timestamp": str,
        "humedad": float
    },
    "temperatura_ambiente": {
        "id": str,
        "timestamp": str,
        "temperatura": float
    },
    "nivel_luz": {
        "id": str,
        "timestamp": str,
        "luz": float
    },
    "estado_rele": {
        "id": str,
        "timestamp": str,
        "estado": str,
        "duracion": float
    },
    "eventos_riego": {
        "id": str,
        "inicio": str,
        "fin": str,
        "duracion": float,
        "motivo": str,
        "humedad_pre": float,
        "humedad_post": float
    }
}

# === Validación de tipos y rangos ===
def validar_datos(coleccion, data):
    if coleccion not in CATALOGO:
        raise ValueError(f"Colección desconocida: {coleccion}")

    esquema = CATALOGO[coleccion]

    # Verificar que todos los atributos estén presentes
    for campo, tipo in esquema.items():
        if campo not in data:
            raise ValueError(f"Campo faltante '{campo}' en {coleccion}")
        valor = data[campo]
        if not isinstance(valor, (tipo, int)) and tipo is float:
            raise ValueError(f"Campo '{campo}' debe ser numérico")
        if tipo is str and not isinstance(valor, str):
            raise ValueError(f"Campo '{campo}' debe ser string")

    # Validaciones específicas por tipo de sensor
    if coleccion == "humedad_suelo":
        if not (0 <= data["humedad"] <= 100):
            raise ValueError("Humedad fuera de rango (0–100%)")

    if coleccion == "estado_rele":
        if data["estado"] not in ["ON", "OFF"]:
            raise ValueError("Estado del relé debe ser ON/OFF")

    if coleccion == "eventos_riego":
        if data["motivo"] not in ["automático", "manual"]:
            raise ValueError("Motivo debe ser 'automático' o 'manual'")

    return True


# === Función callback MQTT ===
def on_message(client, userdata, msg):
    try:
        payload = msg.payload.decode()
        data = json.loads(payload)

        coleccion = data.get("coleccion")
        if not coleccion:
            print("El mensaje no tiene 'coleccion'.")
            return

        # Validar datos según catálogo
        validar_datos(coleccion, data)

        # Validar timestamp o fecha ISO
        for campo in ["timestamp", "inicio", "fin"]:
            if campo in data:
                try:
                    data[campo] = datetime.fromisoformat(data[campo].replace("Z", "+00:00"))
                except Exception:
                    raise ValueError(f"Formato de fecha inválido en campo '{campo}'")

        # Guardar en Firestore
        db.collection(coleccion).add(data)
        print(f" Guardado en Firestore colección '{coleccion}': {data}")

    except json.JSONDecodeError:
        print(" Mensaje no es JSON válido.")
    except ValueError as e:
        print(f"Validación fallida: {e}")
    except Exception as e:
        print(f" Error general: {e}")

# === Configuración MQTT ===
broker = "0.0.0.0"  # O IP del broker
port = 1883
topic = "sensor/#"   # Escucha todos los subtemas

client = mqtt.Client()
client.on_message = on_message
client.connect(broker, port)
client.subscribe(topic)

print(" Subscriber MQTT conectado y validando datos...")
client.loop_forever()
