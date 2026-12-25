"""Upload the verified release to a dedicated COS prefix, then check anonymous reads."""
import hashlib
import os
import re
from pathlib import Path
from urllib.request import urlopen


def publish(upload, read, folder, revision):
    if not re.fullmatch("[0-9a-f]{40}", revision):
        raise ValueError("Invalid revision")
    name = "AICookie-WorkBuddy.zip"
    body = (folder / name).read_bytes()
    checksum = (folder / (name + ".sha256")).read_bytes()
    if checksum != f"{hashlib.sha256(body).hexdigest()}  {name}\n".encode():
        raise ValueError("Invalid package checksum")
    for version in (revision, "latest"):
        for suffix, content in (("", body), (".sha256", checksum)):
            key = f"workbuddy/{version}/{name}{suffix}"
            upload(key, content)
            if read(key) != content:
                raise RuntimeError("Download mismatch: " + key)


def main():
    from qcloud_cos import CosConfig, CosS3Client
    region, bucket = os.environ["COS_REGION"], os.environ["COS_BUCKET"]
    if not re.fullmatch("ap-[a-z0-9-]+", region) or not re.fullmatch("[a-z0-9-]+-[0-9]+", bucket):
        raise ValueError("Invalid COS configuration")
    client = CosS3Client(CosConfig(Region=region, SecretId=os.environ["COS_SECRET_ID"],
                                  SecretKey=os.environ["COS_SECRET_KEY"], Scheme="https"))
    origin = f"https://{bucket}.cos.{region}.myqcloud.com/"

    def upload(key, data):
        client.put_object(Bucket=bucket, Key=key, Body=data,
                          ContentType="application/zip" if key.endswith(".zip") else "text/plain",
                          CacheControl="no-cache")

    def read(key):
        with urlopen(origin + key, timeout=30) as response:
            return response.read(8 * 1024 * 1024)

    publish(upload, read, Path("dist"), os.environ["GITHUB_SHA"])
    print(origin + "workbuddy/latest/AICookie-WorkBuddy.zip")


if __name__ == "__main__":
    main()
