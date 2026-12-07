package main

import (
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
