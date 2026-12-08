package main

import (
	"context"
	"crypto/sha256"
	"crypto/tls"
	"crypto/x509"
	_ "embed"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"net/url"
	"regexp"
	"strconv"
	"strings"
	"time"
)

// Set by tools/build-updater.sh for each release package.
var target, buildTag string

//go:embed roots.pem
var roots []byte

const releasesURL = "https://api.github.com/repos/Tim-Peyote/Relay/releases?per_page=100"
const downloadBase = "https://github.com/Tim-Peyote/Relay/releases/download/"
const maxArchive = 128 << 20

var tagPattern = regexp.MustCompile(`^(?:build-([0-9]{3,6})|portable-([0-9]{3,6})-alpha\.([0-9]{1,5}))$`)
var suffixes = map[string]string{"brick": "TRIMUI-Brick-Pro.zip", "banana": "BananaOS-RG-DS-Plus.tar.gz", "arm64": "Linux-aarch64.tar.gz", "armhf": "Linux-armhf.tar.gz"}

type version struct{ number, alpha int }

func parseTag(tag string) (version, bool) {
	m := tagPattern.FindStringSubmatch(tag)
	if m == nil {
		return version{}, false
	}
	if m[1] != "" {
		n, _ := strconv.Atoi(m[1])
		return version{n, 100000}, true
	}
	n, _ := strconv.Atoi(m[2])
	a, _ := strconv.Atoi(m[3])
	return version{n, a}, true
}
func (v version) newer(o version) bool {
	return v.number > o.number || v.number == o.number && v.alpha > o.alpha
}

type asset struct {
	Name, Digest string
	Size         int64
}
type release struct {
	Tag               string `json:"tag_name"`
	Draft, Prerelease bool
	Assets            []asset
}
type offer struct {
	tag   string
	asset asset
}

func assetName(v version, platform string) string {
	if v.alpha == 100000 {
		return fmt.Sprintf("Relay-build-%03d-%s", v.number, suffixes[platform])
	}
	return fmt.Sprintf("Relay-%03d-alpha%d-%s", v.number, v.alpha, suffixes[platform])
}

type httpStatus int

func (s httpStatus) Error() string { return fmt.Sprintf("GitHub HTTP %d", int(s)) }

func selectRelease(rows []release, current, platform string) (offer, error) {
	cur, ok := parseTag(current)
	suffix := suffixes[platform]
	if !ok || suffix == "" {
		return offer{}, errors.New("unknown local release")
	}
	best := cur
	var out offer
	for _, r := range rows {
		v, ok := parseTag(r.Tag)
		if !ok || r.Draft || !v.newer(best) || r.Prerelease != (v.alpha != 100000) || (cur.alpha == 100000 && r.Prerelease) {
			continue
		}
		name := assetName(v, platform)
		for _, a := range r.Assets {
			if a.Name != name {
				continue
			}
			best = v
			out = offer{r.Tag, a}
			break
		}
	}
	if out.tag != "" {
		h, e := hex.DecodeString(strings.TrimPrefix(out.asset.Digest, "sha256:"))
		if !strings.HasPrefix(out.asset.Digest, "sha256:") || e != nil || len(h) != sha256.Size || out.asset.Size < 1 || out.asset.Size > maxArchive {
			return offer{}, errors.New("invalid release metadata")
		}
	}
	return out, nil
}
func client() *http.Client {
	pool, err := x509.SystemCertPool()
	if err != nil || pool == nil {
		pool = x509.NewCertPool()
	}
	pool.AppendCertsFromPEM(roots)
	return &http.Client{Timeout: 4 * time.Minute, Transport: &http.Transport{TLSClientConfig: &tls.Config{RootCAs: pool, MinVersion: tls.VersionTLS12}, TLSHandshakeTimeout: 15 * time.Second, ResponseHeaderTimeout: 25 * time.Second}, CheckRedirect: func(req *http.Request, via []*http.Request) error {
		h := req.URL.Hostname()
		if len(via) > 6 || req.URL.Scheme != "https" || (h != "github.com" && !strings.HasSuffix(h, ".githubusercontent.com")) {
			return errors.New("unexpected download redirect")
		}
		return nil
	}}
}
func get(ctx context.Context, c *http.Client, addr string) (io.ReadCloser, error) {
	req, err := http.NewRequestWithContext(ctx, "GET", addr, nil)
	if err != nil {
		return nil, err
	}
	req.Header.Set("User-Agent", "Relay-handheld-updater/1")
	res, err := c.Do(req)
	if err != nil {
		return nil, err
	}
	if res.StatusCode != 200 {
		res.Body.Close()
		return nil, httpStatus(res.StatusCode)
	}
	return res.Body, nil
}
func latest(ctx context.Context, c *http.Client, current, platform string) (offer, error) {
	addr := releasesURL
	var best offer
	bestVersion, _ := parseTag(current)
	for page := 1; page <= 10; page++ {
		body, err := get(ctx, c, fmt.Sprintf("%s&page=%d", addr, page))
		if err == httpStatus(http.StatusForbidden) || err == httpStatus(http.StatusTooManyRequests) {
			return webOffer(ctx, c, current, platform)
		}
		if err != nil {
			return offer{}, err
		}
		var rows []release
		err = json.NewDecoder(io.LimitReader(body, 4<<20)).Decode(&rows)
		body.Close()
		if err != nil {
			return offer{}, err
		}
		found, err := selectRelease(rows, current, platform)
		if err != nil {
			return offer{}, err
		}
		if v, ok := parseTag(found.tag); ok && v.newer(bestVersion) {
			best, bestVersion = found, v
		}
		if len(rows) < 100 {
			return best, nil
		}
	}
	return offer{}, errors.New("release list too long")
}
func downloadURL(o offer) string {
	return downloadBase + url.PathEscape(o.tag) + "/" + url.PathEscape(o.asset.Name)
}
