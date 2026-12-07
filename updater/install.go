package main

import (
	"archive/tar"
	"archive/zip"
	"compress/gzip"
	"context"
	"crypto/sha256"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path"
	"path/filepath"
	"strings"
	"syscall"
	"time"
)

const store = ".relay-updates"

func syncDir(dir string) error {
	f, e := os.Open(dir)
	if e != nil {
		return e
	}
	defer f.Close()
	e = f.Sync()
	if errors.Is(e, syscall.EINVAL) || errors.Is(e, syscall.ENOTSUP) {
		return nil
	}
	return e
}
func writeState(name, value string) error {
	f, e := os.CreateTemp(store, "state-")
	if e != nil {
		return e
	}
	defer os.Remove(f.Name())
	if _, e = f.WriteString(value + "\n"); e == nil {
		e = f.Sync()
	}
	ce := f.Close()
	if e != nil {
		return e
	}
	if ce != nil {
		return ce
	}
	if e = os.Rename(f.Name(), filepath.Join(store, name)); e != nil {
		return e
	}
	return syncDir(store)
}
func readTag(name string) string {
	data, e := os.ReadFile(filepath.Join(store, name))
	if e != nil {
		return ""
	}
	s := strings.TrimSpace(string(data))
	if _, ok := parseTag(s); ok {
		return s
	}
	return ""
}
func lock(name string) (*os.File, error) {
	if e := os.MkdirAll(store, 0700); e != nil {
		return nil, e
	}
	f, e := os.OpenFile(filepath.Join(store, name), os.O_CREATE|os.O_RDWR, 0600)
	if e != nil {
		return nil, e
	}
	if e = syscall.Flock(int(f.Fd()), syscall.LOCK_EX|syscall.LOCK_NB); e != nil {
		f.Close()
		return nil, e
	}
	return f, nil
}

// Only official runtime files enter the new, private staging directory.
func managed(n string) bool {
	switch n {
	case "relay", "relay-update", "release.id", "text.atlas":
		return true
	}
	return strings.HasPrefix(n, "factory/") || strings.HasPrefix(n, "licenses/")
}

type unpacker struct {
	dest      string
	remaining int64
	seen      map[string]bool
}

func (u *unpacker) file(full string, size int64, reader io.Reader) error {
	if !strings.HasPrefix(full, "Relay/") {
		return nil
	}
	n := strings.TrimPrefix(full, "Relay/")
	if n == "" || path.Clean(n) != n || strings.ContainsAny(n, "\\:\x00") || strings.HasPrefix(n, "/") || n == ".." || strings.HasPrefix(n, "../") {
		return errors.New("invalid archive path")
	}
	if !managed(n) {
		return nil
	}
	if size < 0 || size > u.remaining || u.seen[n] || len(u.seen) > 4096 {
		return errors.New("invalid archive contents")
	}
	u.seen[n] = true
	u.remaining -= size
	dst := filepath.Join(u.dest, filepath.FromSlash(n))
	if e := os.MkdirAll(filepath.Dir(dst), 0755); e != nil {
		return e
	}
	mode := os.FileMode(0644)
	if n == "relay" || n == "relay-update" {
		mode = 0755
	}
	f, e := os.OpenFile(dst, os.O_CREATE|os.O_EXCL|os.O_WRONLY, mode)
	if e != nil {
		return e
	}
	_, e = io.CopyN(f, reader, size)
	if e == nil {
		var end [1]byte
		num, err := reader.Read(end[:])
		if num != 0 || err != io.EOF {
			e = errors.New("invalid member length or checksum")
		}
	}
	if e == nil {
		e = f.Sync()
	}
	ce := f.Close()
	if e != nil {
		return e
	}
	return ce
}
func extract(archive, dest, tag, platform string) error {
	u := unpacker{dest, 192 << 20, map[string]bool{}}
	if platform == "brick" {
		z, e := zip.OpenReader(archive)
		if e != nil {
			return e
		}
		defer z.Close()
		for _, f := range z.File {
			if f.FileInfo().IsDir() {
				continue
			}
			if !f.Mode().IsRegular() {
				return errors.New("non-file in package")
			}
			r, e := f.Open()
			if e != nil {
				return e
			}
			e = u.file(f.Name, int64(f.UncompressedSize64), r)
			r.Close()
			if e != nil {
				return e
			}
		}
	} else {
		f, e := os.Open(archive)
		if e != nil {
			return e
		}
		defer f.Close()
		gz, e := gzip.NewReader(f)
		if e != nil {
			return e
		}
		defer gz.Close()
		tr := tar.NewReader(gz)
		for {
			hdr, e := tr.Next()
			if e == io.EOF {
				break
			}
			if e != nil {
				return e
			}
			if hdr.Typeflag == tar.TypeDir {
				continue
			}
			if hdr.Typeflag != tar.TypeReg {
				return errors.New("non-file in package")
			}
			if e = u.file(hdr.Name, hdr.Size, tr); e != nil {
				return e
			}
		}
	}
	for _, n := range []string{"relay", "relay-update", "text.atlas", "release.id", "factory/cues-v2.pcm"} {
		if !u.seen[n] {
			return fmt.Errorf("package missing %s", n)
		}
	}
	id, e := os.ReadFile(filepath.Join(dest, "release.id"))
	if e != nil || strings.TrimSpace(string(id)) != tag+" "+platform {
		return errors.New("package target or version mismatch")
	}
	return filepath.WalkDir(dest, func(p string, d os.DirEntry, e error) error {
		if e == nil && d.IsDir() {
			return syncDir(p)
		}
		return e
	})
}

// A datagram is a complete snapshot. Only the Relay UI subscribes to this stream.
type transferMeter struct {
	done, total int64
	last        time.Time
}

func (m *transferMeter) send(phase int) {
	if os.Getenv("RELAY_PROGRESS") == "1" {
		fmt.Fprintf(os.Stdout, "%d %d %d\n", phase, m.done, m.total)
	}
	m.last = time.Now()
}
func (m *transferMeter) Write(chunk []byte) (int, error) {
	m.done += int64(len(chunk))
	if m.done == m.total || time.Since(m.last) >= 200*time.Millisecond {
		m.send(1)
	}
	return len(chunk), nil
}
func stage(ctx context.Context, c *http.Client, o offer, platform string) error {
	tmp, e := os.MkdirTemp(store, "work-")
	if e != nil {
		return e
	}
	defer os.RemoveAll(tmp)
	body, e := get(ctx, c, downloadURL(o))
	if e != nil {
		return e
	}
	defer body.Close()
	archive := filepath.Join(tmp, "download")
	f, e := os.Create(archive)
	if e != nil {
		return e
	}
	hash := sha256.New()
	meter := transferMeter{total: o.asset.Size}
	meter.send(1)
	size, e := io.Copy(io.MultiWriter(f, hash, &meter), io.LimitReader(body, o.asset.Size+1))
	ce := f.Close()
	if e != nil {
		return e
	}
	if ce != nil {
		return ce
	}
	meter.send(2)
	if size != o.asset.Size || fmt.Sprintf("sha256:%x", hash.Sum(nil)) != o.asset.Digest {
		return errors.New("release checksum failed")
	}
	runtime := filepath.Join(tmp, "runtime")
	if e = os.Mkdir(runtime, 0755); e != nil {
		return e
	}
	meter.send(3)
	if e = extract(archive, runtime, o.tag, platform); e != nil {
		return e
	}
	meter.send(4)
	// A complete directory can already exist after power loss before writing pending.
	dst := filepath.Join(store, o.tag)
	if _, e = os.Stat(dst); e == nil {
		if o.tag == readTag("active") {
			return nil
		}
		if e = os.RemoveAll(dst); e != nil {
			return e
		}
	} else if !os.IsNotExist(e) {
		return e
	}
	if e = os.Rename(runtime, dst); e != nil {
		return e
	}
	if e = syncDir(store); e != nil {
		return e
	}
	return writeState("pending", o.tag)
}
func storedOffer() (string, string) {
	b, e := os.ReadFile(filepath.Join(store, "offer"))
	if e != nil {
		return "", ""
	}
	fields := strings.Fields(string(b))
	if len(fields) != 3 || fields[2] != target {
		return "", ""
	}
	if _, ok := parseTag(fields[0]); !ok {
		return "", ""
	}
	return fields[0], fields[1]
}
func check(auto bool) int {
	f, e := lock("install.lock")
	if e != nil {
		fmt.Fprintln(os.Stderr, e)
		if errors.Is(e, syscall.EWOULDBLOCK) {
			return 13
		}
		return 12
	}
	defer f.Close()
	if p := readTag("pending"); p != "" {
		pv, _ := parseTag(p)
		bv, _ := parseTag(buildTag)
		if pv.newer(bv) {
			return 10
		}
	}
	if auto {
		if s, e := os.Stat(filepath.Join(store, "checked")); e == nil && time.Since(s.ModTime()) >= 0 && time.Since(s.ModTime()) < 24*time.Hour {
			tag, _ := storedOffer()
			ov, _ := parseTag(tag)
			bv, _ := parseTag(buildTag)
			if ov.newer(bv) {
				return 16
			}
			return 14
		}
	}
	c := client()
	o, e := latest(context.Background(), c, buildTag, target)
	if e != nil {
		fmt.Fprintln(os.Stderr, e)
		return 11
	}
	if o.tag != "" {
		if o.tag == readTag("trying") && auto {
			return 15
		}
		if e = writeState("offer", o.tag+" "+o.asset.Digest+" "+target); e != nil {
			return 12
		}
	} else {
		os.Remove(filepath.Join(store, "offer"))
	}
	if e = writeState("checked", buildTag); e != nil {
		fmt.Fprintln(os.Stderr, e)
	}
	if o.tag != "" {
		return 16
	}
	return 0
}
func install(ctx context.Context, c *http.Client, tag, digest string) int {
	f, e := lock("install.lock")
	if e != nil {
		return 13
	}
	defer f.Close()
	approved, sha := storedOffer()
	if tag == "" || approved != tag || sha != digest {
		return 17
	}
	if readTag("pending") == tag {
		return 10
	}
	o, e := latest(ctx, c, buildTag, target)
	if e != nil {
		fmt.Fprintln(os.Stderr, e)
		return 11
	}
	if o.tag != approved || o.asset.Digest != sha {
		return 17
	}
	if e = stage(ctx, c, o, target); e != nil {
		fmt.Fprintln(os.Stderr, e)
		return 12
	}
	os.Remove(filepath.Join(store, "offer"))
	return 10
}
