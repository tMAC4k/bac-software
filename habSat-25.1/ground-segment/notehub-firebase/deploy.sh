#!/bin/bash

# Load .env file
if [ ! -f .env ]; then
  echo "Missing .env file. Copy .env.example and set your variables."
  exit 1
fi

export $(grep -v '^#' .env | xargs)

if [ -z "$WEBHOOK_SECRET" ] || [ -z "$GOOGLE_CLOUD_PROJECT" ]; then
  echo "WEBHOOK_SECRET and GOOGLE_CLOUD_PROJECT must be set in the .env file."
  exit 1
fi

gcloud functions deploy notecard_webhook \
  --gen2 \
  --runtime python311 \
  --region europe-west6 \
  --source . \
  --entry-point notecard_webhook \
  --trigger-http \
  --set-env-vars WEBHOOK_SECRET=$WEBHOOK_SECRET,GOOGLE_CLOUD_PROJECT=$GOOGLE_CLOUD_PROJECT
