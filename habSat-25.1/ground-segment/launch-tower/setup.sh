#!/bin/bash

SERVICE_NAME="launch_tower"
USER_NAME=$(id -un)
USER_HOME=$(eval echo "~$USER_NAME")
SCRIPT_PATH="$USER_HOME/launch_tower.py"
SERVICE_FILE="/etc/systemd/system/${SERVICE_NAME}.service"

# Make sure the script is executable
chmod +x "$SCRIPT_PATH"

# Create systemd service file
sudo tee "$SERVICE_FILE" > /dev/null <<EOF
[Unit]
Description=Launch Tower Service
After=network.target

[Service]
ExecStart=/usr/bin/python3 $SCRIPT_PATH
WorkingDirectory=$WORKING_DIR
Restart=on-failure
RestartSec=5
User=root
Environment=PYTHONUNBUFFERED=1

[Install]
WantedBy=multi-user.target
EOF

# Reload systemd, enable and start the service
sudo systemctl daemon-reexec
sudo systemctl daemon-reload
sudo systemctl enable "$SERVICE_NAME"
sudo systemctl start "$SERVICE_NAME"

echo "Service '$SERVICE_NAME' installed and started as root."

