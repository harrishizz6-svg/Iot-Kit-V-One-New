import json

# Settings
TEST_MODE = True   # True = always send an email, False = only when soil is dry
THRESHOLD = 30
FIELD = "Soil moisture"

# Accept text, a full result object, or a plain list of records
records = parameter[1]
if isinstance(records, str):
    records = json.loads(records)
while isinstance(records, dict) and "data" in records and FIELD not in records:
    records = records["data"]
if isinstance(records, dict):
    records = [records]
if not records:
    raise ValueError("No sensor records. Received: " + str(parameter[1])[:300])

# Last record in the list = latest reading
latest = records[-1]
if isinstance(latest, dict) and isinstance(latest.get("data"), dict):
    latest = latest["data"]

# Find the field, ignoring capitals, spaces and underscores
raw_value = None
for key in latest:
    if str(key).lower().replace(" ", "").replace("_", "") == FIELD.lower().replace(" ", ""):
        raw_value = latest[key]
if raw_value is None or str(raw_value).strip() == "":
    raise ValueError("No '" + FIELD + "' value. Latest record: " + str(latest)[:300])

# Works with 25, "25", "25.7" or "25%"
moisture = float(str(raw_value).replace("%", "").strip())

if TEST_MODE or moisture < THRESHOLD:
    if moisture < THRESHOLD:
        output[1] = "[Warning] Your Plants Need Water!"
        message = "which is below the threshold of " + str(THRESHOLD)
    else:
        output[1] = "[Test] Soil moisture is " + str(moisture)
        message = "which is not below the threshold of " + str(THRESHOLD)
    output[2] = (
        "<p>The current soil moisture is <b>" + str(moisture) + "</b>, "
        + message + ".</p><br>"
    )
    output[3] = {"moisture": moisture}
