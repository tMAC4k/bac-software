#!/bin/bash

set -e

SERVICE_NAME="lora_groundstation"
SERVICE_PATH="/etc/systemd/system/$SERVICE_NAME.service"
USER_NAME=$(id -un)
USER_HOME=$(eval echo "~$USER_NAME")
PYTHON_PATH="$USER_HOME/.venv/bin/python"
SCRIPT_PATH="$USER_HOME/$SERVICE_NAME.py"
LOG_DIR="$USER_HOME/lora_data"

echo "Setting up LoRa Ground Station..."

# === Ensure script, config, secrets exist ===
if [ ! -f "$SERVICE_NAME.py" ]; then
  echo "❌ File '$SERVICE_NAME.py' not found in current directory!"
  echo "   Please make sure you're running setup.sh from the same folder as $SERVICE_NAME.py"
  exit 1
fi

# cp -n config.toml.example config.toml
# cp -n secrets.env.example secrets.env

# === Setup systemd service ===
echo "   Writing systemd service to ${SERVICE_PATH}"

sudo tee "${SERVICE_PATH}" > /dev/null <<EOF
[Unit]
Description=LoRa Receiver Service
After=network.target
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

# === Reminder ===
echo ""
echo "Setup complete."
echo "   systemd service created at ${SERVICE_PATH}"
echo "   To enable and start the service, run:"
echo "   sudo systemctl daemon-reload"
echo "   sudo systemctl enable ${SERVICE_NAME}.service"
echo "   sudo systemctl start ${SERVICE_NAME}.service"
echo ""

echo "[REMINDER] Don't forget to:"
echo "1. Create a virtual environment:"
echo "   python3 -m venv .venv --system-site-packages"
echo "   source .venv/bin/activate"
echo "   pip install --upgrade pip setuptools wheel"
echo "   pip install -r requirements.txt"
echo ""
echo "   ...or use uv (https://github.com/astral-sh/uv):"
echo "   uv venv"
echo "   source .venv/bin/activate"
echo "   uv pip install -r requirements.txt"
echo ""
echo "2. Edit 'config.toml' and 'secrets.env' with your actual values."
echo "   You can test manually using:"
echo "   source .venv/bin/activate && python lora_receiver.py"
echo ""
echo "[DONE]"

