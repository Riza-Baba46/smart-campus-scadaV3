import json
import sys
import threading
import unittest
from pathlib import Path
from urllib.request import urlopen
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from local_demo import Demo, reading, make_server

class DemoTests(unittest.TestCase):
    def test_boundaries(self):
        for d,s,p in [(-1,'MEASURING',None),(60,'FULL',100),(70,'FULL',100),(85,'MEDIUM',75),(100,'MEDIUM',50),(115,'MEDIUM',25),(130,'EMPTY',0),(150,'EMPTY',0)]:
            self.assertEqual(reading(d),(s,p))
    def test_queue_simulation(self):
        d=Demo(); d.set_wifi(False); d.set_distance(130); d.set_distance(130)
        self.assertEqual(d.snapshot()['pending'],1)
        d.set_distance(-1); self.assertFalse(d.snapshot()['sensor_valid'])
        d.set_distance(85); self.assertEqual(d.snapshot()['pending'],2)
        d.set_wifi(True); self.assertEqual(d.snapshot()['pending'],0)
    def test_http(self):
        d=Demo(); srv=make_server(d,port=0); t=threading.Thread(target=srv.serve_forever,daemon=True); t.start()
        try:
            base=f'http://127.0.0.1:{srv.server_port}'
            with urlopen(base+'/') as r: self.assertIn(b'/api/reading',r.read())
            d.set_distance(100)
            with urlopen(base+'/api/reading') as r: self.assertEqual(json.load(r)['level_percent'],50)
        finally: srv.shutdown();srv.server_close();t.join()
if __name__=='__main__': unittest.main()
