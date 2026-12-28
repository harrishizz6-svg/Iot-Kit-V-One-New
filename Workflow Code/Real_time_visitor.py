import json

threshold = 10
TEST_MODE = True   # True = always send a test email. False = real alerts only

# Look through the query data for records that contain "Obstacle"
queue = [parameter[1]]
records = []
while queue:
    item = queue.pop(0)
    if isinstance(item, dict) and "Obstacle" in item:
        records.append(item)
    elif isinstance(item, dict):
        queue.extend(item.values())
    elif isinstance(item, list):
        queue.extend(item)

people = None

if not records:
    print("No 'Obstacle' data found. Received:", str(parameter[1])[:300])
else:
    value = records[-1]["Obstacle"]
    if isinstance(value, list) and value:
        value = value[-1]
    try:
        people = int(float(value))
    except (TypeError, ValueError, OverflowError):
        print("Obstacle is not a number:", repr(value))

msgbody = None

if people is not None and people > threshold:
    subject = "[Alert] Close the Gate "
    msgbody = '<p>Number of customers has reached the treshold. Kindly close the gate.</p><br>'
elif TEST_MODE:
    subject = "[Test] Gate alert check"
    received = str(parameter[1])[:300].replace("<", "(").replace(">", ")").replace("{", "(").replace("}", ")")
    msgbody = ("<p>This is a test, not an alert.</p>"
               "<p>Records found: " + str(len(records)) + "</p>"
               "<p>Customer count read: " + str(people) + "</p>"
               "<p>Data received: " + received + "</p>")

if msgbody is not None:
    output[1] = subject
    output[2] = msgbody
    output[3] = json.dumps({"people": people})
    print("Email prepared:", subject, "| count:", people)
else:
    print("No email. Count:", people, "| threshold:", threshold)

# end your code here #
