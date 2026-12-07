package main

import (
	"crypto/sha256"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
)

// At this point the running application has acknowledged a successful boot and
// closed its audio and sample handles. The confirmed stage stays bootable until
// the last rename. Older launchers select it using their embedded base version.
func consolidate() error {
	tag := readTag("active")
	if tag != buildTag || !validRuntime(tag) {
		return nil
	}
	stage := filepath.Join(store, tag)
	abs, err := filepath.Abs(stage)
	if err != nil || os.Getenv("RELAY_RUNTIME") != abs {
		return err
	}
	guard, err := lock("install.lock")
	if err != nil {
		return err
	}
	defer guard.Close()
	if readTag("active") != tag {
		return nil
	}
	// Keep update temporaries inside the private store even after power loss.
	tmp, err := os.MkdirTemp(store, "work-")
	if err != nil {
		return err
	}
	defer os.RemoveAll(tmp)
	next := filepath.Join(tmp, "next")
	installFile := func(name string) error {
		src := filepath.Join(stage, name)
		if err := os.Link(src, next); err != nil {
			if err := copyRuntimeFile(src, next); err != nil {
				return err
			}
		}
		if err := os.Rename(next, name); err != nil {
			return err
		}
		// POSIX rename can leave both links when a retry sees the same inode.
		os.Remove(next)
		return syncDir(filepath.Dir(name))
	}
	err = filepath.WalkDir(stage, func(p string, d fs.DirEntry, err error) error {
		if err != nil {
			return err
		}
		n, err := filepath.Rel(stage, p)
		if err != nil {
			return err
		}
		if n == "." {
			return nil
		}
		if d.IsDir() {
			if !managed(n + "/") {
				return filepath.SkipDir
			}
			if err := os.Mkdir(n, 0755); err != nil && !os.IsExist(err) {
				return err
			}
			s, err := os.Lstat(n)
			if err != nil {
				return err
			}
			if !s.IsDir() {
				return fmt.Errorf("invalid runtime directory %s", n)
			}
			return syncDir(filepath.Dir(n))
		}
		if !managed(n) || n == "release.id" || n == "relay-update" {
			return nil
		}
		if !d.Type().IsRegular() {
			return fmt.Errorf("invalid runtime file %s", n)
		}
		return installFile(n)
	})
	if err != nil {
		return err
	}
	if err := removeRetiredTemplates(); err != nil {
		return err
	}
	for _, n := range []string{"release.id", "relay-update"} {
		if err := installFile(n); err != nil {
			return err
		}
	}
	// From here the base launcher and all base assets are at the confirmed tag.
	if err := os.Remove(filepath.Join(store, "active")); err != nil {
		return err
	}
	if err := syncDir(store); err != nil {
		return err
	}
	_ = os.RemoveAll(tmp)
	cleanup("")
	return nil
}

// These three files were distributed under factory/templates through alpha 8.
// Keep any edited copy, and leave the separate user templates directory alone.
func removeRetiredTemplates() error {
	dir := filepath.Join("factory", "templates")
	info, err := os.Lstat(dir)
	if os.IsNotExist(err) || (err == nil && !info.IsDir()) {
		return nil
	}
	if err != nil {
		return err
	}
	expected := map[string]string{
		"Big Beat.rlt":      "c784288534254d3a37a40b51cb123d2dcd64847ef1226500b805b20877df50e4",
		"Drum and Bass.rlt": "e1269c12ed9b28b8d1de0eff0b5ede85c8ceacd952645026639007c8ce98f901",
		"Liquid DnB.rlt":    "aad9e59c52219d0d3a5c70a52c5bed7d3d74153f457cf3785fb77fdad4732e29",
	}
	for name, digest := range expected {
		path := filepath.Join(dir, name)
		file, err := os.Lstat(path)
		if os.IsNotExist(err) {
			continue
		}
		if err != nil {
			return err
		}
		if !file.Mode().IsRegular() || file.Size() != 856467 {
			continue
		}
		data, err := os.ReadFile(path)
		if err != nil {
			return err
		}
		if fmt.Sprintf("%x", sha256.Sum256(data)) == digest {
			if err := os.Remove(path); err != nil {
				return err
			}
		}
	}
	return syncDir(dir)
}

func copyRuntimeFile(src, dst string) error {
	r, err := os.Open(src)
	if err != nil {
		return err
	}
	defer r.Close()
	mode := os.FileMode(0644)
	switch filepath.Base(src) {
	case "relay", "relay-update":
		mode = 0755
	}
	f, err := os.OpenFile(dst, os.O_CREATE|os.O_EXCL|os.O_WRONLY, mode)
	if err != nil {
		return err
	}
	_, err = io.Copy(f, r)
	if err == nil {
		err = f.Sync()
	}
	closeErr := f.Close()
	if err != nil {
		return err
	}
	return closeErr
}

func usablePending() string {
	tag := readTag("pending")
	p, _ := parseTag(tag)
	base, _ := parseTag(buildTag)
	if tag != "" && p.newer(base) && validRuntime(tag) {
		return tag
	}
	if tag != "" {
		_ = os.Remove(filepath.Join(store, "pending"))
	}
	return ""
}
