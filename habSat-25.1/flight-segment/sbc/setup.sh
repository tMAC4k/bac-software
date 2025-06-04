#!/bin/bash
SERVICE_NAME="flight_ops"
SERVICE_PATH="/etc/systemd/system/$SERVICE_NAME.service"
USER_NAME=$(id -un)
USER_HOME=$(eval echo "~$USER_NAME")
PYTHON_PATH="$USER_HOME/.venv/bin/python"
SCRIPT_PATH="$USER_HOME/flight_ops.py"
LOG_DIR="$USER_HOME/flight_data"
CONFIG_FILE="/boot/firmware/config.txt"
SERVICE_PATH="/etc/systemd/system/flight_ops.service"

# === Check flight_ops.py ===
if [ ! -f "$SCRIPT_PATH" ]; then
    echo "[ERROR] flight_ops.py not found at $SCRIPT_PATH"
    exit 1
fi

# === Create log dir ===
echo "[INFO] Creating log directory at $LOG_DIR..."
mkdir -p "$LOG_DIR"
chown "$(whoami):$(whoami)" "$LOG_DIR"

# === Install system dependencies ===
echo "[INFO] Installing system packages required for Python modules..."
sudo apt update
sudo apt install -y libcap-dev python3-libcamera libcamera-apps libcamera-dev

# === Camera setup ===
echo "[INFO] Configuring camera overlays..."
CAM0_LINE="dtoverlay=imx708,cam0"
CAM1_LINE="dtoverlay=imx708,cam1"
AUTO_DETECT_LINE="camera_auto_detect=0"

for LINE in "$CAM0_LINE" "$CAM1_LINE" "$AUTO_DETECT_LINE"; do
    grep -qF "$LINE" "$CONFIG_FILE" || echo "$LINE" | sudo tee -a "$CONFIG_FILE" > /dev/null
done

# === Systemd service setup ===
echo "Creating systemd service file at $SERVICE_PATH..."

sudo tee "$SERVICE_PATH" > /dev/null <<EOF
[Unit]
Description=High Altitude Balloon Flight Script
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=$USER_NAME
WorkingDirectory=$USER_HOME
Environment=PYTHONUNBUFFERED=1
ExecStart="$PYTHON_PATH" "$SCRIPT_PATH"
StandardOutput=journal
StandardError=journal
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
EOF

echo "Reloading systemd and enabling $SERVICE_NAME service..."
sudo systemctl daemon-reexec
sudo systemctl daemon-reload
sudo systemctl enable "$SERVICE_NAME.service"
sudo systemctl restart "$SERVICE_NAME.service"

echo "Service setup complete."

# === Reminder ===
echo ""
echo "[REMINDER] Setup complete. Don't forget to:"
echo "1. Create a virtual environment:"
echo "   python3 -m venv .venv --system-site-packages"
echo "   source .venv/bin/activate"
echo "   pip install -r requirements.txt"
echo ""
echo "   ...or use uv (https://github.com/astral-sh/uv):"
echo "   uv venv"
echo "   source .venv/bin/activate"
echo "   uv pip install -r requirements.txt"
echo ""
echo "2. Create your secrets.env file from the template:"
echo "   cp secrets.env.example secrets.env"
echo ""
echo "[DONE] Reboot required to apply camera config."
