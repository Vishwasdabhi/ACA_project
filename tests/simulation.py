import gzip
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from make_sample import record, write_sample

BINARY = Path(sys.argv.pop(1))


class Simulation(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name) / "case.trace"

    def invoke(self, model, *options, valid=True):
        cmd = [BINARY, model, self.path, *map(str,options)]
        proc = subprocess.run(cmd, capture_output=True, text=True)
        if valid:
            self.assertEqual(proc.returncode, 0, proc.stderr)
            return json.loads(proc.stdout)
        self.assertNotEqual(proc.returncode, 0)
        self.assertTrue(proc.stderr)

    def test_empty_and_constant_directions(self):
        for model in ("tage", "llbp", "llbpx"):
            self.path.write_bytes(b"")
            s = self.invoke(model)
            self.assertEqual(s["conditional"], 0)
            self.assertIsNone(s["mpki"])
            self.assertIsNone(s["accuracy_pct"])
            for taken in (True, False):
                self.path.write_bytes(record(0x100,"cond",taken)*1024 + record(0x104))
                s = self.invoke(model, "--warmup",512)
                self.assertEqual(s["conditional"],512)
                self.assertEqual(s["instructions"],513)
                self.assertEqual(s["incorrect"],0)
                self.assertEqual(s["accuracy_pct"],100)

    def test_mixed_and_intervals(self):
        write_sample(self.path)
        for model in ("tage", "llbp", "llbpx"):
            first = self.invoke(model, "--measure",1234)
            last = self.invoke(model, "--warmup",1234)
            full = self.invoke(model)
            self.assertEqual(full["instructions"],6145)
            self.assertEqual(full["conditional"],2048)
            self.assertEqual(full["incorrect"], first["incorrect"]+last["incorrect"])
            self.assertEqual(full["conditional"],full["correct"]+full["incorrect"])
            self.assertAlmostEqual(full["mpki"],1000*full["incorrect"]/6145,places=5)
            self.assertAlmostEqual(full["accuracy_pct"],100*full["correct"]/2048,places=5)
            self.assertEqual(full,self.invoke(model))
            if model != "tage":
                self.assertGreater(full["accepted_allocations"],0)
                self.assertGreater(full["pb_providers"],0)

    def test_bad_input(self):
        self.invoke("tage",valid=False)
        self.path.write_bytes(b"partial")
        self.invoke("tage",valid=False)
        self.path.write_bytes(record(1,"cond",True))
        self.invoke("tage",valid=False)
        self.path.write_bytes(record(0) * 2)
        self.invoke("llbp","--measure",3,valid=False)
        self.invoke("llbpx","--warmup",3,valid=False)
        self.invoke("invalid",valid=False)
        for flag,value in [("--ctt",3),("--switch",8),("--depth",12),("--hth",0),("--warmup",-1)]:
            self.invoke("llbpx",flag,value,valid=False)
        self.invoke("llbp","--ctt",6144,valid=False)
        self.invoke("llbpx","--depth",64,"--ctt",6144,valid=False)
        self.path.write_bytes(gzip.compress(bytes(6400))[:-5])
        self.invoke("tage",valid=False)

    def test_raw_gzip_and_register_classification(self):
        records = []
        for i in range(256):
            pc = 0xffff800000001000 + 64 * (i % 16)
            records.append(record(pc))
            records.append(record(pc+4, "cond", bool(i & 1)))
            records.append(record(pc+8, "call", True))
            indirect_call = record(pc+12, "call", True)
            indirect_call[14] = 1
            records.append(indirect_call)
            records.append(record(pc+16, "ret", True))
            indirect_jump = record(pc+20, "jump", True)
            indirect_jump[12] = 1
            records.append(indirect_jump)
        records.append(record(0xffff800000001004))
        raw = b"".join(records)
        for model in ("tage", "llbp", "llbpx"):
            self.path.write_bytes(raw)
            expected = self.invoke(model)
            self.assertEqual(expected["instructions"], 1537)
            self.assertEqual(expected["conditional"], 256)
            self.path.write_bytes(gzip.compress(raw))
            self.assertEqual(self.invoke(model), expected)


if __name__ == "__main__":
    unittest.main()
