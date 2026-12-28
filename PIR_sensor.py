THRESHOLD = 0      # alert when motion is greater than this value
DEBUG = False      # set True once to email yourself the raw data structure

p = parameter[1]

# Find the list of records, whatever shape the data arrives in
if isinstance(p, dict):
    records = p.get("data") or []
elif isinstance(p, list):
    records = p
else:
    records = []

if DEBUG:
    output[1] = "[Debug] Sensor data structure"
    output[2] = "<p>type: {}</p><p>{}</p>".format(type(p).__name__, str(p)[:500])
    output[3] = 2
elif len(records) > 0:
    latest = records[-1]   # newest record if there are no timestamps
    # NEW: if there are timestamps, pick the newest one in any order
    timed = [r for r in records if isinstance(r, dict) and r.get("insertion_timestamp")]
    if timed:
        latest = max(timed, key=lambda r: str(r["insertion_timestamp"]))

    raw_motion = latest.get("Motion", 0) if isinstance(latest, dict) else 0

    if str(raw_motion).lower() == "true":   # NEW: also accept "true"
        raw_motion = 1

    try:
        motion = float(raw_motion)
    except (TypeError, ValueError):
        motion = 0

    if motion > THRESHOLD:
        output[1] = "[Alert] Motion Detected!"
        output[2] = (
            "<p>There is movement outside of your house. Please go and check.</p>"
            "<p>Motion reading: <b>{}</b> (threshold: {})</p><br>"
        ).format(motion, THRESHOLD)
        output[3] = 2
        output[4] = True   # NEW: turn the LED ON (use the slider to turn it OFF)
