# Start your code below, you can access parameter values as normal list starting from index 1 e.g. i = parameter[1], you can write to output value as normal list starting from index 1 e.g. output[1]= 1+1

import json

# Settings
threshold = 30
alert_when = "below"   # "below" or "above" the threshold
test_mode = True       # True = email on every run, False = email only on alert
field = ""             # leave empty to find the field automatically

# Get the list of readings
obj = parameter[1]
if isinstance(obj, str):
    obj = json.loads(obj)
while isinstance(obj, dict) and "data" in obj:
    obj = obj["data"]
if isinstance(obj, dict):
    obj = [obj]
if not obj:
    raise ValueError("No sensor readings received")

# Get the latest reading (last in the list)
latest = obj[-1]
if isinstance(latest.get("data"), dict):
    latest = latest["data"]

# Find the sensor field
if field == "":
    matches = []
    others = []
    for key in latest:
        name = key.lower()
        try:
            float(str(latest[key]).replace("%", ""))
        except ValueError:
            continue
        if "moisture" in name or "level" in name:
            matches.append(key)
        elif name != "index" and name != "id" and "time" not in name and "date" not in name:
            others.append(key)
    if len(matches) == 1:
        field = matches[0]
    elif len(matches) == 0 and len(others) == 1:
        field = others[0]
if field not in latest:
    raise ValueError("Set field to one of: " + ", ".join(latest.keys()))

value = float(str(latest[field]).replace("%", ""))

# Check the reading
if alert_when == "above":
    alert = value > threshold
else:
    alert = value < threshold

# Prepare the email
if alert or test_mode:
    if alert:
        output[1] = "[Warning] " + field + " is " + alert_when + " " + str(threshold)
    else:
        output[1] = "[Test] " + field + " is normal"
    output[2] = "<p>The current " + field + " is <b>" + str(value) + "</b>. Alert set for " + alert_when + " " + str(threshold) + ".</p><br>"
    output[3] = {"value": value}

# end your code here #
