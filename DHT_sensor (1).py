# Start your code below

GAS_THRESHOLD  = 1300   # gas alarm level
TEMP_THRESHOLD = 35     # temperature alarm level (C)
TEST_MODE      = True   # True = always send an email. Set False to email only when over threshold.

data = parameter[1]
if isinstance(data, dict):
    records = data.get("data", [])
else:
    records = data

latest = {}
if records:
    latest = records[len(records) - 1]
    if isinstance(latest, dict) and isinstance(latest.get("data"), dict):
        latest = latest["data"]

subject = ""
msgbody = ""

if isinstance(latest, dict) and "Gas detector" in latest:
    gas = float(latest["Gas detector"])
    if TEST_MODE or gas > GAS_THRESHOLD:
        subject = "[Warning] Gas Reading"
        msgbody = ('<p>Current gas value ' + str(int(gas)) +
                   '. Please open the window to provide better ventilation.</p><br>')

elif isinstance(latest, dict) and "Temperature" in latest:
    temp = float(latest["Temperature"])
    hum  = latest.get("Humidity", "-")
    if TEST_MODE or temp > TEMP_THRESHOLD:
        subject = "[Warning] Kitchen Temperature"
        msgbody = ('<p>Current temperature ' + str(temp) + ' C, humidity ' +
                   str(hum) + ' %. Please turn on the fan.</p><br>')

elif TEST_MODE:
    subject = "[Test] Smart Kitchen email"
    msgbody = '<p>Test email - no sensor data found in the query.</p><br>'

if subject != "":
    output[1] = subject
    output[2] = msgbody
    output[3] = 2

# end your code here #
