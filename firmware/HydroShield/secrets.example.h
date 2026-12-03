#pragma once
// Copy to secrets.h. Do not commit or share secrets.h.
#define WIFI_SSID "YOUR_2_4_GHZ_WIFI"
#define WIFI_PASS "YOUR_WIFI_PASSWORD"
#define HYDRO_URL "https://YOUR-DEPLOYMENT.vercel.app/api/readings"
#define HYDRO_DEVICE_ID "hydroshield-esp32-01"
#define HYDRO_DEVICE_KEY "YOUR_RANDOM_DEVICE_KEY"
// Insert the trusted root CA PEM for the actual deployment certificate chain.
// Verify the chain with a trusted browser / openssl on your PC; never use setInsecure().
static const char ROOT_CA[] = R"PEM(-----BEGIN CERTIFICATE-----
REPLACE_WITH_THE_TRUSTED_ROOT_CA_PEM
-----END CERTIFICATE-----
)PEM";
