# Start your code below, you can access parameter values as normal list starting from index 1 e.g. i = parameter[1], you can write to output value as normal list starting from index 1 e.g. output[1]= 1+1
import json

# ===== SETTINGS =====
THRESHOLD = 35       # alert when the temperature is above this
TEST_MODE = True     # True = always send an email, False = normal use
RECIPIENT = ""       # only needed if output[4] is connected to the Email node's "to"
# ====================

raw = None           # temperature exactly as received
temp = None          # temperature as a number
received = None

# 1. Read the latest temperature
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

    # Find the temperature field, ignoring upper/lower case
    for key in item:
        if str(key).strip().lower() == "temperature":
            raw = item[key]

    temp = float(raw)
    if temp != temp:                 # NaN
        temp = None
except Exception:
    temp = None                      # reported by the "missing" email below

# 2. Decide which email to send, if any
subject = None
body = None

if temp is None:
    details = type(received).__name__ + ": " + str(received)[:300]
    details = details.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    subject = "[Warning] Temperature Reading Missing!"
    body = "<p>No valid temperature reading was found.</p><p>Data received: " + details + "</p><br>"
elif temp > THRESHOLD:
    subject = "[Warning] Temperature Reading over Threshold!"
    body = "<p>The current temperature value " + str(raw) + " is over the threshold of " + str(THRESHOLD) + ".</p><br>"
elif TEST_MODE:
    subject = "[Test] Temperature Alert"
    body = "<p>This is a test. The current temperature value is " + str(raw) + " and the threshold is " + str(THRESHOLD) + ".</p><br>"

# 3. Pass it to the Email node
if subject is not None:
    output[1] = subject
    output[2] = body
    output[3] = {"temperature": raw, "threshold": THRESHOLD}
    if RECIPIENT:
        output[4] = RECIPIENT

# end your code here #
