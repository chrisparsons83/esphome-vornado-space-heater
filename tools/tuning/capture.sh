#!/bin/bash
# Steps the Heater through every state the decoder tests need, over IR, and
# snapshots each one bright (just after a press) and dimmed (30 s later), then
# the off Countdown and the blank Display. Takes about 10 minutes.
#
#   tools/tuning/capture.sh secrets.yaml OUT_DIR heater-cam.local
#
# Start with the Heater on in Low Heat at 68, with no Heater Timer; it ends that
# way too. It uses the device's web server, so the IR buttons needn't be enabled
# in Home Assistant. While the region map is wrong the Display reads as
# unreadable, so the device's own controller presses nothing meanwhile.
set -u
SECRETS=$1; OUT=$2; DEVICE=$3
mkdir -p "$OUT"
field() { grep "^$1" "$SECRETS" | sed 's/^[^:]*: *//; s/"//g'; }
USER_=$(field web_username); PASS=$(field web_password)
start=$(date +%s.%N)
stamp() { printf '%7.2f' "$(echo "$(date +%s.%N) - $start" | bc)"; }
press() {
  local code
  for _ in 1 2 3; do
    code=$(curl -s -m 5 -u "$USER_:$PASS" -X POST -d '' -o /dev/null -w '%{http_code}' "http://$DEVICE/button/$1/press")
    [ "$code" = 200 ] && break
    sleep 1
  done
  echo "$(stamp) press $1 [$code]"
  sleep 1.3
}
snap() {
  for _ in 1 2 3; do curl -s -f -m 10 -o "$OUT/$1.jpg" "http://$DEVICE:8081/" && break; sleep 1; done
  echo "$(stamp) snap $1"
}
both() { sleep 1.5; snap "$1_bright"; sleep 32; snap "$1_dim"; }
cancel_timer() { press Timer; press Timer; sleep 6; }

press %2B; press -;                                   both low_heat_68
press Mode;                                           both high_heat_68
press Mode;                                           both fan_only
press Mode; press %2B; press %2B; press %2B; press %2B; both low_heat_72
press -; press -; press -; press -
# With a Heater Timer running, the #22 capture showed a Set Temperature of 69,
# so these are named for it. Check each snapshot, and rename any that differ.
press Timer; press %2B; press %2B; press %2B; sleep 6; both low_heat_69_timer_3
cancel_timer
press Timer; press -; sleep 6;                        both low_heat_69_timer_12
cancel_timer
press Mode; press Timer; press -; sleep 6;            both high_heat_69_timer_12
cancel_timer; press Mode; press Mode; sleep 4
press Timer; press -; press -; press -; sleep 6;      both low_heat_69_timer_10
cancel_timer
# Off: snapshots as fast as they come, through the Countdown
curl -s -m 5 -u "$USER_:$PASS" -X POST -d '' -o /dev/null "http://$DEVICE/button/Power/press"
off=$(date +%s.%N); echo "$(stamp) press Power (off)"
for i in $(seq 1 30); do
  curl -s -m 3 -o "$OUT/countdown_at_$i.jpg" "http://$DEVICE:8081/"
  echo "countdown_at_$i $(echo "$(date +%s.%N) - $off" | bc) s after the press"
done
sleep 20; snap off
press Power; sleep 3; snap back_on
