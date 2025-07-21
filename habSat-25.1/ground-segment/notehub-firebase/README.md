# Notecard → Firestore Telemetry Relay

This Cloud Function accepts HTTP POST requests from Blues Notehub and stores selected telemetry fields in Firestore.

## 🌐 What it does

- Parses Notehub JSON webhook payloads
- Extracts:
  - `status`
  - `temperature` → `temp`
  - `voltage`
  - `best_lat` and `best_long`
- Uses the `when` timestamp to create Firestore document IDs
- Saves data to the `MCU2` collection

## 🔐 Security

This function expects a Bearer token in the `Authorization` header, e.g.:

Authorization: Bearer your-secret-token

To allow Notehub to access your function, you **must allow unauthenticated invocations** when prompted during deployment:

Allow unauthenticated invocations of new function [notecard_webhook]? (y/N)? 

Answer: Y

Although the function allows unauthenticated access at the infrastructure level, it performs its own authentication by requiring a valid Bearer token in each request. This keeps your data secure while allowing Notehub to send telemetry without Google IAM integration.

## 🚀 Deploying

1. Install the [gcloud CLI](https://cloud.google.com/sdk/docs/install)
2. Enable Firestore and Cloud Functions in your GCP project
3. Copy and edit the environment:

```bash
cp .env.example .env
# then edit .env and insert your secret token and GCP project ID
```

4. Deploy:

```bash
./deploy.sh
```

## 🔄 Integration with Notehub

- Use the "Google Cloud" preset
- Select `data.qo` as the Notefile
- Set **Transform Data** to **"No Transformation"**
- Add the token you used above to the **Authorization Token** field

---

Feel free to modify `main.py` to suit your own telemetry format.
