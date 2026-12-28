# Start your code below
from datetime import datetime, timedelta

THRESHOLD = 1             # NEW: 5 counts = 1 mail
TZ_OFFSET_HOURS = 8       # Malaysia = UTC+8
NOTIFY_NO_MAIL = True     # True = also send an email when there is no mail/parcel
MANUAL_RESET_TIME = ""    # "" = off. Example: "2026-12-01 10:03:00"

def get_records(raw):
    records = raw.get("data", []) if isinstance(raw, dict) else raw
    if isinstance(records, dict):
        records = [records]
    flat = []
    for item in records if isinstance(records, list) else []:
        if isinstance(item, list):
            flat.extend([x for x in item if isinstance(x, dict)])
        elif isinstance(item, dict):
            flat.append(item)
    return flat

def get_value(rec):
    try:
        return float(rec.get("Obstacle"))
    except (TypeError, ValueError):
        return None

def get_time(rec):
    return str(rec.get("insertion_timestamp") or "").replace("T", " ")

try:
    records = sorted(get_records(parameter[1]), key=get_time)
    records = [r for r in records if get_time(r)[:19] >= MANUAL_RESET_TIME]

    today = (datetime.utcnow() + timedelta(hours=TZ_OFFSET_HOURS)).strftime("%Y-%m-%d")

    count = None          # latest count from the ESP32
    mail_today = 0
    latest_ts = None

    for rec in records:
        v = get_value(rec)
        if v is None:
            continue
        latest_ts = rec.get("insertion_timestamp")
        if v <= 0:        # RESET: the button sets the count to 0
            v = 0
            mail_today = 0
        elif count is not None and v > count and get_time(rec)[:10] == today:
            mail_today += int(v - count)
        count = v

    mail_today = mail_today // THRESHOLD              # NEW: every 5 counts = 1 mail
    if count is not None and count < THRESHOLD:       # NEW: below 5 = no mail yet
        count = 0                                     # NEW

    if count is not None and count > 0:
        output[1] = "[Notifications] Mail/Parcel Received (" + str(mail_today) + " today)"
        output[2] = ("<p>There is a mail/parcel in your mailbox.</p>"
                     "<p>Mail/parcels received today: <b>" + str(mail_today) + "</b></p>"
                     "<p>Detected at: " + str(latest_ts) + "</p><br>")
        output[3] = mail_today

    elif NOTIFY_NO_MAIL:
        output[1] = "[Notifications] No Mail/Parcel"
        output[2] = ("<p>There is no mail/parcel in your mailbox.</p>"
                     "<p>Mail/parcels received today: <b>" + str(mail_today) + "</b></p>"
                     "<p>Checked at: " + str(latest_ts) + "</p><br>")
        output[3] = mail_today

except Exception as e:
    output[1] = "[Notifications] Script Error"
    output[2] = "<p>Python block error: " + str(e) + "</p>"
    output[3] = 1

# end your code here #
