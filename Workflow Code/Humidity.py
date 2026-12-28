# Start your code below, you can access parameter values as normal list starting from index 1 e.g. i = parameter[1], you can write to output value as normal list starting from index 1 e.g. output[1]= 1+1
import json

# ===== SETTINGS =====
THRESHOLD = 50       # alert when the humidity is below this
TEST_MODE = True     # True = always send an email, False = normal use
RECIPIENT = ""       # only needed if output[4] is connected to the Email node's "to"
# ====================

raw = None           # humidity exactly as received
humd = None          # humidity as a number
received = None

# 1. Read the latest humidity
try:
    received = parameter[1]
    item = received

    # Unwrap JSON text, {"data": [...]} and lists until we reach the latest record
    for _ in range(6):
        if isinstance(item, (str, bytes)):
            item = json.loads(item)
        elif isinstance(item, (list, tuple)):
            item = item[-1]          # last record = newest
        elif isinstance(item, dict) and "data" in item:
            item = item["data"]
        else:
            break

    # Find the humidity field, ignoring upper/lower case
    for key in item:
        if str(key).strip().lower() == "humidity":
            raw = item[key]

    humd = float(raw)
    if humd != humd:                 # NaN
        humd = None
except Exception:
    humd = None                      # reported by the "missing" email below

# 2. Decide which email to send, if any
subject = None
body = None

if humd is None:
    details = type(received).__name__ + ": " + str(received)[:300]
    details = details.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    subject = "[Warning] Humidity Reading Missing!"
    body = "<p>No valid humidity reading was found.</p><p>Data received: " + details + "</p><br>"
elif humd < THRESHOLD:
    subject = "[Warning] Humidity Reading below Threshold!"
    body = "<p>The current humidity value " + str(raw) + " is below the threshold of " + str(THRESHOLD) + ".</p><br>"
elif TEST_MODE:
    subject = "[Test] Humidity Alert"
    body = "<p>This is a test. The current humidity value is " + str(raw) + " and the threshold is " + str(THRESHOLD) + ".</p><br>"

# 3. Pass it to the Email node
if subject is not None:
    output[1] = subject
    output[2] = body
    output[3] = {"humidity": raw, "threshold": THRESHOLD}
    if RECIPIENT:
        output[4] = RECIPIENT

# end your code here #
