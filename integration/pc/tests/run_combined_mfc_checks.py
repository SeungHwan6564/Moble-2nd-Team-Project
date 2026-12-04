"""장비 없는 MFC/비전 회귀: 명시한 저장 사진/모델만 ASCII 임시 경로에 복사한다."""
from pathlib import Path
import argparse,os,shutil,subprocess,tempfile
root=Path(__file__).resolve().parents[3]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--opencv-root',type=Path,required=True)
args=p.parse_args()
fixture=Path(tempfile.mkdtemp(prefix='mfc234_'))
files=['integration/pc/config/yolo.yml','integration/pc/config/work_recipes.ini','integration/pc/assets/top_yolo_46fd595.onnx',
       'vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg',
       'vision/top_yolo/dataset/images/val/mcp3008_normal_1792388239113560.jpg']
for name in files:
    dest=fixture/name;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(root/name,dest)
env={k.upper():v for k,v in os.environ.items()}
env['OPENCVROOT']=str(args.opencv_root.resolve())
env['MFCFIXTUREROOT']=str(fixture)
env['PATH']=str(args.opencv_root.resolve()/'x64/vc16/bin')+os.pathsep+env['PATH']
result=subprocess.run(['cmd','/c',str(Path(__file__).with_name('run_mfc_checks.cmd'))],cwd=root,env=env,capture_output=True)
(root/'build/combined_mfc234.log').write_bytes(result.stdout+result.stderr)
print((result.stdout+result.stderr).decode('utf-8','replace')[-4000:])
print('Fixture/evidence preserved:',fixture)
raise SystemExit(result.returncode)
