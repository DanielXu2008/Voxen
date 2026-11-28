import csv, sys
from pathlib import Path
import matplotlib.pyplot as plt

default_path = Path(__file__).resolve().parent.parent / "build" / "pitch.csv"
path = sys.argv[1] if len(sys.argv) > 1 else default_path

with open(path) as f:
    rows = [r for r in csv.DictReader(f) if r["voiced"] == "1"]
t = [float(r["time"]) for r in rows]
hz = [float(r["hz"]) for r in rows]

plt.figure(figsize=(12, 5))
plt.plot(t, hz, ".", markersize=3)
plt.yscale("log")  # equal spacing per semitone
names = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
for midi in range(36, 85):  # C2..C6
    f = 440 * 2 ** ((midi - 69) / 12)
    plt.axhline(f, color="0.85" if "#" in names[midi % 12] else "0.6", linewidth=0.5)
    if "#" not in names[midi % 12]:
        plt.text(0, f, f"{names[midi % 12]}{midi // 12 - 1}", fontsize=7, va="center")
plt.ylim(min(hz) / 1.1, max(hz) * 1.1)
plt.xlabel("time (s)")
plt.ylabel("pitch (Hz, log scale)")
plt.show()
