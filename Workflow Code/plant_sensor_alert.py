# Start your code below

# ---- SETTINGS: change only these 4 lines ----
sensor = "Soil moisture"   # "Temperature", "Humidity" or "Soil moisture"
limit = 30                 # your alert limit
alert_when = "below"       # "above" or "below"
always_send = True         # True = email on every run, False = email only for alerts
# ---------------------------------------------

unit = " C" if sensor == "Temperature" else "%"

# The input can be a plain list, or a dictionary with the list inside "data"
records = parameter[1]
if isinstance(records, dict):
    records = records.get("data", records)
if isinstance(records, dict):
    records = [records]

# Take the last record, and open up any values grouped inside it
latest = records[-1] if records else {}
fields = {}
if isinstance(latest, dict):
    for key in latest:
        if isinstance(latest[key], dict):
            fields.update(latest[key])
        else:
            fields[key] = latest[key]

# Find the chosen sensor value
raw = None
for key in fields:
    if str(key).strip().lower() == sensor.lower():
        raw = fields[key]

# Convert to a number. Missing, text or impossible values count as "no reading"
try:
    value = float(raw)
    if not (-20 <= value <= 100):
        value = None
except (TypeError, ValueError):
    value = None

# Decide which message to send
subject = None
body = None

if value is None:
    subject = "[Warning] No " + sensor + " Reading!"
    body = "No valid " + sensor.lower() + " reading was found. Please check the sensor and its wiring."
else:
    reading = "The current " + sensor.lower() + " is " + str(round(value, 1)) + unit + ". The limit is " + str(limit) + unit + "."
    if (alert_when == "above" and value > limit) or (alert_when == "below" and value < limit):
        subject = "[Warning] Your Plants Need Water!"
        body = reading + " Please water your plants."
    elif always_send:
        subject = "[OK] " + sensor + " is normal"
        body = reading

# Send the results to the Email block
if subject is not None:
    shown = "none" if value is None else str(round(value, 1))
    output[1] = subject
    output[2] = "<p>" + body + "</p><br>"
    output[3] = '{"sensor": "' + sensor + '", "value": "' + shown + '", "limit": "' + str(limit) + '"}'

# end your code here #
