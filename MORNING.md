# Morning checklist (about 20 minutes)

1. **Unzip** `neo-dimetrix-complete.zip` to `D:\neo-dimetrix` (not inside OneDrive). Open **Anaconda Prompt**:
```
conda activate neodim
cd /d D:\neo-dimetrix
dir
```
`dir` must show `setup_all.bat`, `backend`, `web`, `firmware_kit`. If it shows only another `neo-dimetrix` folder, `cd neo-dimetrix` first.
2. `setup_all.bat` then `run_all.bat`. You should see `14/14 checks passed` twice and "ALL GOOD".
3. Open http://127.0.0.1:8000 and http://127.0.0.1:8001 and log in (`admin@demo.local` / `ChangeMe!123`). Click through Dashboard, a SAM child, Devices, Device QA, and `/parent`.
4. Send `docs\HARDWARE_TEAM_BRIEF.md` to both hardware teams (tokens privately, from `backend\seed_tokens_*.txt`; create real device tokens in the Devices page).
5. Answer the 5 open questions below, or tell me "assume".
6. Push to GitHub (new repo, not the firmware repo):
```
conda install -c conda-forge git -y
git init
git add .
git commit -m "Neo Dimetrix software platform"
git branch -M main
git remote add origin https://github.com/SaiPrasath007/Neo_Dimetrix_Platform.git
git push -u origin main
```
