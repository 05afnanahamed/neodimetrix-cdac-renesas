# curl examples (Windows Anaconda Prompt / cmd; curl ships with Windows 10+)

```
set BASE=http://127.0.0.1:8000
set TOKEN=PASTE_DEVICE_TOKEN
cd /d D:\neo-dimetrix

curl -i %BASE%/api/v1/time

curl -i -X POST %BASE%/api/v1/device/records -H "Authorization: Bearer %TOKEN%" -H "Content-Type: application/json" --data-binary @docs\examples\batch_aries.json
:: RA6E2 instance: use batch_ra6e2.json and its own token and port 8001

:: run the same command again: both records come back as k=1 (duplicate)

curl -i -X POST "%BASE%/api/v1/device/records?fmt=csv" -H "Authorization: Bearer %TOKEN%" -H "Content-Type: application/json" --data-binary @docs\examples\batch_aries.json

curl -i -X POST "%BASE%/api/v1/device/history?fmt=csv" -H "Authorization: Bearer %TOKEN%" -H "Content-Type: application/json" --data-binary @docs\examples\history.json

curl -i "%BASE%/api/v1/device/roster?fmt=csv&lim=5" -H "Authorization: Bearer %TOKEN%"

curl -i -X POST %BASE%/api/v1/device/heartbeat -H "Authorization: Bearer %TOKEN%" -H "Content-Type: application/json" --data-binary @docs\examples\heartbeat.json

:: bad token -> 401
curl -i -X POST %BASE%/api/v1/device/records -H "Authorization: Bearer nope" -H "Content-Type: application/json" --data-binary @docs\examples\batch_aries.json
```
In the ARIES batch file the device code is `ARIES01`; the token must belong to that device (seed prints it in `backend\seed_tokens_aries_v3.txt`).
Optional HMAC (device registered with `--hmac`), Python one-liner for the signature:
```
python -c "import hmac,hashlib,sys;print(hmac.new(sys.argv[1].encode(),open(sys.argv[2],'rb').read(),hashlib.sha256).hexdigest())" SECRET docs\examples\batch_aries.json
curl -i -X POST %BASE%/api/v1/device/records -H "Authorization: Bearer %TOKEN%" -H "X-Sig: PASTE_HEX" -H "Content-Type: application/json" --data-binary @docs\examples\batch_aries.json
```
