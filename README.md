ML-Based Real-Time Phishing URL Detection System

A browser-based phishing URL detection prototype that combines URL feature extraction, a machine-learning classifier, and a Chrome extension to warn users about potentially malicious links.
 Overview

The project is designed to inspect links before a user opens them. The Chrome extension detects link interaction and sends the URL to a locally running prediction API. The API extracts lexical features from the URL and passes them to a Random Forest classifier, which returns a prediction and confidence value. The extension can display a warning and prevent navigation when a URL is classified as malicious.

 Features

- Chrome extension for monitoring links on web pages.
- URL lexical feature extraction, including URL length, special-character patterns, IP-address usage, and suspicious keywords.
- FastAPI endpoint for receiving URLs and returning predictions.
- Random Forest classification for malicious/safe URL prediction.
- Warning and blocked-page flow for URLs classified as malicious.

Architecture

1. The browser extension detects a link interaction.
2. It sends the URL to the local FastAPI service (`http://localhost:8000/predict`).
3. The backend extracts numerical URL features.
4. The Random Forest model predicts whether the URL is malicious or safe.
5. The extension uses the response to warn the user and, for a malicious result, block navigation.

 Technology Stack

- Python
- FastAPI
- JavaScript
- Chrome Extensions
- Random Forest
- URL lexical feature extraction

 Running the Project

The exact commands depend on the files and model artifact included in this repository. A typical local setup is:

```bash
# Create and activate a virtual environment
python -m venv .venv

# Windows
.venv\Scripts\activate

# macOS/Linux
source .venv/bin/activate

# Install the backend dependencies
pip install -r requirements.txt

# Start the API (adjust the module name if your entry file differs)
uvicorn main:app --reload --host 127.0.0.1 --port 8000
```

Then load the Chrome extension:
1. Open `chrome://extensions`.
2. Enable **Developer mode**.
3. Select **Load unpacked**.
4. Choose the extension directory.
5. Keep the API running locally while testing the extension.

 Update the command above to match the actual backend filename and confirm that the trained model file is present before publishing.

 Project Scope and Notes

This is an academic prototype. The model's accuracy, false-positive rate, latency, and performance on unseen URLs should be reported only after testing against a documented dataset. A local API at `localhost` is intended for development/testing and is not a public production deployment.

 Contributors

Collaborative academic project. My contribution focused on the frontend/browser-extension workflow and URL feature extraction. The machine-learning model training was handled by a teammate.

 Future Improvements

- Evaluate with a separate, unseen test dataset.
- Add precision, recall, F1-score, and confusion-matrix reporting.
- Improve handling of API downtime and network errors.
- Package and deploy the prediction service securely for broader use.
- Add tests for benign, suspicious, malformed, and edge-case URLs.
