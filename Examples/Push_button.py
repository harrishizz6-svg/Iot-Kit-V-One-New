# Start your code below, you can access parameter values as normal list starting from index 1 e.g. i = parameter[1], you can write to output value as normal list starting from index 1 e.g. output[1]= 1+1

p = parameter[1]

# NEW: works if V-ONE sends a plain list, or {"data": [...]}
if isinstance(p, dict):
    records = p.get("data") or []
elif isinstance(p, list):
    records = p
else:
    records = []

presses = [r for r in records
           if isinstance(r, dict) and str(r.get("Button1")).lower() in ("1", "1.0", "true")]

if presses:
    latest = max(str(r.get("insertion_timestamp", "")) for r in presses)

    output[1] = "[Alert] Step Trigger"
    output[2] = ("<p>Someone just walking at your house. Please go and check.</p>"
                 "<p><b>Date:</b> " + latest[:10] + "<br>"
                 "<b>Time:</b> " + latest[11:19] + "</p>")
    output[3] = {"time": latest}
    output[4] = True   # NEW: turn the LED ON (use the slider to turn it OFF)

# end your code here #
