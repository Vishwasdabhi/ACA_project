import gzip
import hashlib
import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import fetch_traces


class Response(io.BytesIO):
    def __init__(self, data, header):
        super().__init__(data)
        self.headers = {"Content-Range":header}


class Acquisition(unittest.TestCase):
    def test_chunk_order_and_checksum(self):
        data = bytes(range(251)) * 20000
        def reply(req, timeout):
            limits = req.get_header("Range").removeprefix("bytes=")
            first,last = map(int,limits.split("-"))
            return Response(data[first:last+1],f"bytes {first}-{last}/{len(data)}")
        meta = dict(bytes=len(data), md5=hashlib.md5(data).hexdigest())
        with patch.object(fetch_traces, "urlopen", reply):
            out = io.BytesIO()
            fetch_traces.download_full("example.gz",out,meta)
            self.assertEqual(out.getvalue(),data)
            with self.assertRaisesRegex(ValueError,"checksum"):
                fetch_traces.download_full("example.gz",io.BytesIO(),dict(meta,md5="bad"))
        with patch.object(fetch_traces, "urlopen", return_value=Response(data,"wrong")):
            with self.assertRaisesRegex(ValueError,"range"):
                fetch_traces.download_full("example.gz",io.BytesIO(),meta)

    def test_prefix_preserves_lookahead(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            raw = bytes(range(64))*100
            src = folder / "source.gz"
            src.write_bytes(gzip.compress(raw))
            info = fetch_traces.fetch("nodeapp-nodeapp",folder,12,src)
            out = folder / info["file"]
            self.assertEqual(gzip.decompress(out.read_bytes()),raw[:13*64])
            old = out.read_bytes()
            with self.assertRaisesRegex(ValueError,"too short"):
                fetch_traces.fetch("nodeapp-nodeapp",folder,1000,src)
            self.assertEqual(out.read_bytes(),old)


if __name__ == "__main__":
    unittest.main()
