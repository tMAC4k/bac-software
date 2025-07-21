from flask import Request
from markupsafe import escape
import functions_framework
from google.cloud import firestore
from datetime import datetime

db = firestore.Client()

@functions_framework.http
def notecard_webhook(request: Request):
    try:
        event = request.get_json(silent=True)
        if not event or 'body' not in event or 'when' not in event:
            return "Missing required fields", 400

        body = event['body']
        timestamp = event['when']
        doc_id = datetime.utcfromtimestamp(timestamp).isoformat() + 'Z'

        data = {
            'status': body.get('status'),
            'temp': body.get('temperature'),
            'voltage': body.get('voltage'),
            'motion': body.get('motion'),
            'best_lat': event.get('best_lat'),
            'best_long': event.get('best_lon'),
        }

        db.collection('MCU2').document(doc_id).set(data)
        return "OK", 200

    except Exception as e:
        print("Error:", e)
        return f"Error: {escape(str(e))}", 500
