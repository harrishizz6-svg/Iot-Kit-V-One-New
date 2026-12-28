# Start your code below

THRESHOLD = 1300     # gas alarm level (same as the ESP32)
TEST_MODE = True     # True = always send an email (for testing). Set False after it works.

data = parameter[1]

# Query "data" port can be a list of readings, or a dict with "data" inside
if isinstance(data, dict):
    records = data.get("data", [])
else:
    records = data

gas = 0
if records:
    latest = records[len(records) - 1]
    if isinstance(latest, dict):
        if "Gas detector" in latest:
            gas = latest["Gas detector"]
        elif isinstance(latest.get("data"), dict):
            gas = latest["data"].get("Gas detector", 0)

gas = float(gas)

if TEST_MODE or gas > THRESHOLD:
    msgbody = ('<p>Current gas value ' + str(int(gas)) +
               ' (threshold ' + str(THRESHOLD) + '). ' +
               'Please open the window to provide better ventilation.</p><br>')
    output[1] = "[Warning] Gas Reading Over Threshold"
    output[2] = msgbody
    output[3] = 2

# end your code here #
