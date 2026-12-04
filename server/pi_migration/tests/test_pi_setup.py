"""PC에서 수행하는 이전 도구 시험. 실제 Pi·systemd·운영 DB는 사용하지 않는다."""
import configparser
import hashlib
import importlib.util
import io
import json
from pathlib import Path, PurePosixPath
import socket
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('pi_setup', ROOT / 'pi_setup.py')
setup = importlib.util.module_from_spec(spec)
spec.loader.exec_module(setup)


class SetupChecks(unittest.TestCase):
    def test_manifest_verifies_then_rejects_corrupt_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            file = folder / 'api.txt'
            file.write_bytes(b'original')
            (folder/'manifest.json').write_text(json.dumps({'files':{'api.txt':hashlib.sha256(b'original').hexdigest()}}))
            with patch.object(setup,'BUNDLE',folder):
                setup.verify_bundle()
                file.write_bytes(b'changed')
                with self.assertRaisesRegex(RuntimeError,'복사 누락'):
                    setup.verify_bundle()

    def test_manifest_rejects_parent_escape(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp)
            (folder/'manifest.json').write_text(json.dumps({'files':{'../escape':'bad'}}))
            with patch.object(setup,'BUNDLE',folder), self.assertRaisesRegex(RuntimeError,'잘못된'):
                setup.verify_bundle()

    def test_password_connection_string_is_quoted(self):
        self.assertEqual(setup.connection_value('a;b"c'),'"a;b""c"')
        with self.assertRaises(RuntimeError): setup.connection_value('pass\nword')

    def test_private_config_never_overwrites_original(self):
        with tempfile.TemporaryDirectory() as tmp:
            file=Path(tmp)/'config.json'
            setup.write_private(file,'first')
            with self.assertRaises(RuntimeError): setup.write_private(file,'second')
            self.assertEqual(file.read_text(),'first')

    def test_install_refuses_existing_folder_before_copy(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(setup,'verify_bundle'), patch.object(setup,'platform_check'), patch.object(setup,'require_user'), patch.object(setup.shutil,'copytree') as copy:
            with self.assertRaisesRegex(RuntimeError,'이미 있습니다'): setup.install(Path(tmp))
            copy.assert_not_called()

    def test_configure_refuses_existing_settings(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(setup,'require_user'):
            target=Path(tmp);(target/'api').mkdir();(target/'INSTALL_SOURCE.json').write_text('{}')
            (target/'api/appsettings.Local.json').write_text('preserved')
            with self.assertRaisesRegex(RuntimeError,'이미 설정'): setup.configure(target)
            self.assertEqual((target/'api/appsettings.Local.json').read_text(),'preserved')

    def test_actual_configure_uses_local_db_and_absolute_image_root(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(setup,'require_user'), patch('builtins.input',side_effect=['192.168.0.204','127.0.0.1','3306','component_inspection','inspection_api']), patch.object(setup.getpass,'getpass',return_value='test;"password'):
            target=Path(tmp);(target/'api').mkdir();(target/'web').mkdir();(target/'INSTALL_SOURCE.json').write_text('{}')
            setup.configure(target)
            config=json.loads((target/'api/appsettings.Local.json').read_text(encoding='utf-8'))
            self.assertEqual(config['InspectionImages']['RootPath'],str(target/'storage/inspection-images'))
            self.assertIn('Port="3306"',config['ConnectionStrings']['InspectionDb'])
            self.assertIn('Password="test;""password"',config['ConnectionStrings']['InspectionDb'])
            self.assertTrue(config['InspectionStorage']['Enabled'])
            self.assertFalse(config['MfcDemo']['Enabled'])
            web=(target/'web/.env').read_text()
            self.assertIn('API_BASE_URL=http://127.0.0.1:5000',web)
            self.assertIn('UI_PREVIEW_ENABLED=false',web)

    def test_windows_rejected_as_pi(self):
        with patch.object(setup.platform,'system',return_value='Windows'):
            with self.assertRaisesRegex(RuntimeError,'ARM64'): setup.platform_check()

    def test_busy_port_rejected_without_killing_owner(self):
        with socket.socket() as listener:
            listener.bind(('127.0.0.1',0));listener.listen()
            with self.assertRaisesRegex(RuntimeError,'포트 사용 중'): setup.port_free(listener.getsockname()[1])

    def test_shell_environment_cannot_override_pi_config(self):
        with patch.dict(setup.os.environ,{'ConnectionStrings__InspectionDb':'private','InspectionImages__RootPath':'wrong','ASPNETCORE_URLS':'wrong','API_BASE_URL':'wrong'},clear=True):
            env=setup.run_environment()
        self.assertNotIn('ConnectionStrings__InspectionDb',env)
        self.assertNotIn('API_BASE_URL',env)
        self.assertEqual(env['DOTNET_ENVIRONMENT'],'Production')

    def test_service_uses_current_user_and_correct_dependencies(self):
        for kind in ('api','web'):
            text=setup.service_text(PurePosixPath('/home/moble/moble-server-pi'),kind,'moble')
            parser=configparser.ConfigParser(interpolation=None);parser.read_string(text)
            self.assertEqual(parser['Service']['User'],'moble')
            self.assertIn('/'+kind+'"',parser['Service']['WorkingDirectory'])
            self.assertNotIn('Password',text)
            if kind=='web':self.assertEqual(parser['Unit']['Requires'],'moble-api.service')
        self.assertEqual(setup.systemd_quote('/home/a%/b'),'"/home/a%%/b"')

    def test_status_only_uses_get_urls_without_evaluation_or_writes(self):
        responses=[(200,b'{}'),(200,b'{"status":"CONNECTED"}'),(200,b'{"items":[]}'),(200,b'<form id="quality-alert-form"></form>')]
        with patch.object(setup,'read_http',side_effect=responses) as http:
            setup.status()
        urls=[call.args[0] for call in http.call_args_list]
        self.assertEqual(len(urls),4)
        self.assertTrue(all(url.startswith('http://127.0.0.1:') for url in urls))
        self.assertFalse(any('/evaluate' in url or '/submissions' in url for url in urls))

    def test_status_refuses_old_simulation_page(self):
        responses=[(200,b'{}'),(200,b'{"status":"CONNECTED"}'),(200,b'{"items":[]}'),(200,('quality-alert-form 가상 데이터로 시험').encode())]
        with patch.object(setup,'read_http',side_effect=responses),self.assertRaises(RuntimeError): setup.status()


if __name__=='__main__':
    unittest.main()
