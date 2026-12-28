# Start your code below, you can access parameter values as normal list starting from index 1 e.g. i = parameter[1], you can write to output value as normal list starting from index 1 e.g. output[1]= 1+1

# ---------- Settings ----------
THRESHOLD = 1             # reading below this = container empty (Obstacle 0 = empty)
CONFIRM_READINGS = 3      # newest N readings must ALL be empty (filters sensor flicker)
ONLY_ON_CHANGE = False    # False: email on every run while empty
                          # True : email only when it turns empty (no repeats)
STALE_AFTER_MINUTES = 15  # newest record older than this = sensor not sending data
SEND_OFFLINE_ALERT = True # True: email "sensor offline" when data is stale
ASSUME_NAIVE_UTC = False  # timestamps WITHOUT a timezone: False = Malaysia time, True = UTC
# ------------------------------

import re
from datetime import datetime, timedelta, timezone

MYT = timezone(timedelta(hours=8))   # Malaysia: UTC+8, no daylight saving
FMT = "%d %b %Y, %I:%M:%S %p"


def parse_ts(value):
    """Parse a timestamp into a timezone-aware datetime (None if impossible)."""
    try:
        s = str(value).strip().replace("Z", "+00:00")
        m = re.match(r"^(.*?\d{2}:\d{2}:\d{2})(\.\d+)?(.*)$", s)
        if m:
            head, frac, tail = m.groups()
            frac = (frac + "000000")[:7] if frac else ""
            tail = re.sub(r"([+-]\d{2})(\d{2})$", r"\1:\2", tail)
            s = head + frac + tail
        dt = datetime.fromisoformat(s)
        if dt.tzinfo is None:
            dt = dt.replace(tzinfo=timezone.utc if ASSUME_NAIVE_UTC else MYT)
        return dt
    except Exception:
        return None


def reading(rec):
    return float(rec["Obstacle"])


def page(title, lines):
    rows = "".join(
        '<tr><td style="padding:4px 12px 4px 0;color:#666;">{}</td><td>{}</td></tr>'.format(k, v)
        for k, v in lines
    )
    return (
        '<div style="font-family:Arial,sans-serif;font-size:14px;color:#222;">'
        '<h3 style="margin:0 0 10px;">{}</h3>'
        '<table style="border-collapse:collapse;font-size:13px;">{}</table></div>'
    ).format(title, rows)


raw = parameter[1]
records = raw.get("data", []) if isinstance(raw, dict) else raw

try:
    now = datetime.now(timezone.utc)

    # Attach a parsed time to each record, then order oldest -> newest by TIME
    # (not by list position), so the newest record is always really the newest.
    stamped = []
    for pos, r in enumerate(records or []):
        ts = parse_ts(r.get("insertion_timestamp"))
        if ts is not None:
            stamped.append((ts, pos, r))
    stamped.sort(key=lambda x: (x[0], x[1]))

    if stamped:
        newest_ts, _, newest = stamped[-1]
        age_min = (now - newest_ts).total_seconds() / 60.0
        device = newest.get("device_name", "Sensor")
        checked = now.astimezone(MYT).strftime(FMT) + " (MYT)"
        last_seen = newest_ts.astimezone(MYT).strftime(FMT) + " (MYT)"

        if age_min > STALE_AFTER_MINUTES:
            # Data is old: the sensor is not sending, so "empty" can't be trusted.
            if SEND_OFFLINE_ALERT:
                output[1] = "[Warning] Cat Feeder Sensor Offline"
                output[2] = page("No recent data from the sensor", [
                    ("Last data received", last_seen),
                    ("Checked at", checked),
                    ("Data age", "{:.0f} minutes".format(age_min)),
                    ("Sensor", device),
                ])
                output[3] = {}
        elif len(stamped) >= CONFIRM_READINGS:
            recent = [x[2] for x in stamped[-CONFIRM_READINGS:]]
            empty_now = all(reading(r) < THRESHOLD for r in recent)

            was_empty = False
            if len(stamped) > CONFIRM_READINGS:
                was_empty = reading(stamped[-CONFIRM_READINGS - 1][2]) < THRESHOLD

            if empty_now and not (ONLY_ON_CHANGE and was_empty):
                output[1] = "[Notification] Refill Cat Food"
                output[2] = page("Cat food container is empty", [
                    ("Action", "Please refill the cat food."),
                    ("Last reading", last_seen),
                    ("Checked at", checked),
                    ("Sensor", device),
                ])
                output[3] = {}
except (KeyError, ValueError, TypeError, IndexError, AttributeError):
    pass

# end your code here #
