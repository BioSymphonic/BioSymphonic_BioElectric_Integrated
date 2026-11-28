import subprocess
import os
import json
import sys

# Paths
script_dir = os.path.dirname(os.path.abspath(__file__))
project_root = os.path.abspath(os.path.join(script_dir, ".."))
espota_path = os.path.join(script_dir, "espota.py")
firmware_path = os.path.join(project_root, ".pio", "build", "lolin_d32_pro", "firmware.bin")
ota_ids_path = os.path.join(script_dir, "ota_ids.json")

# Parse args
do_build = "-build" in sys.argv
only_index = sys.argv.index("--only") if "--only" in sys.argv else None
only_id = int(sys.argv[only_index + 1]) if only_index is not None else None

# Optional build
if do_build:
    print("🔨 Building firmware...")
    build_result = subprocess.run(["platformio", "run"], cwd=project_root)
    if build_result.returncode != 0:
        print("❌ Build failed. Aborting OTA upload.")
        exit(1)

# Get target IDs
if only_id is not None:
    target_ids = [only_id]
else:
    # Load from JSON
    try:
        with open(ota_ids_path, "r") as f:
            target_ids = json.load(f)
    except Exception as e:
        print(f"❌ Failed to load ota_ids.json: {e}")
        exit(1)

# OTA Upload loop
for id_num in target_ids:
    esp_host = f"id-{id_num}.local"
    cmd = [
        "python3",
        espota_path,
        "--ip", esp_host,
        "--port", "3232",
        "--auth", "",
        "--file", firmware_path
    ]

    print(f"📡 Uploading to {esp_host} via OTA...")
    result = subprocess.run(cmd)

    if result.returncode != 0:
        print(f"⚠️ Upload to {esp_host} failed.\n")
    else:
        print(f"✅ Upload to {esp_host} succeeded.\n")
