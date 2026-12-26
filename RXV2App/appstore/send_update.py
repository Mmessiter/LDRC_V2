#!/usr/bin/env python3
"""An update of the iPhone app, on its way to Apple (26 Dec 2026; the generic form of store_update.py).

    send_update.py status                                      what Apple has now; changes nothing
    send_update.py upload <export folder>                      the .ipa -> App Store Connect (altool)
    send_update.py testflight <build number>                   that build -> the testers' group, and its beta review
    send_update.py store <version> <build number> <text file>  the store version: text, review notes and pictures of the one that is live, "What's new" from the file; then DRY RUN
    send_update.py store ... --submit                          ... and into Apple's review. It goes live by itself once approved.

Order: upload, wait until "status" says VALID (5-20 minutes), testflight, store, store --submit.
If Apple says that an agreement is missing: only the account's owner can accept it, at developer.apple.com/account.
"""
import json, os, ssl, subprocess, sys, urllib.error, urllib.request
HERE = os.path.dirname(os.path.abspath(__file__)); APP = '6789857533'; GROUP = '1ae46cad-5df4-4227-a333-a49087a1e4f1'
CERTS = ssl.create_default_context(cafile='/etc/ssl/cert.pem' if os.path.exists('/etc/ssl/cert.pem') else None)      # (PlatformIO's python brings none of its own)
KEY, ISSUER = 'KLS4GZ93JB', '69a6de80-5be5-47e3-e053-5b8c7c11a4d1'


def token(): return subprocess.check_output([sys.executable, HERE + '/asc_token.py', KEY, ISSUER]).decode().strip()


def req(method, path, body=None):
    r = urllib.request.Request('https://api.appstoreconnect.apple.com' + path, method=method, data=json.dumps(body).encode() if body is not None else None,
                               headers={'Authorization': 'Bearer ' + req.token, 'Content-Type': 'application/json'})
    try:
        with urllib.request.urlopen(r, timeout=60, context=CERTS) as f: t = f.read(); return json.loads(t) if t else {}
    except urllib.error.HTTPError as e:
        try: d = json.loads(e.read() or b'{}')
        except ValueError: d = {}
        d['_status'] = e.code
        if any('AGREEMENT' in (x.get('code') or '') for x in d.get('errors', [])): sys.exit("STOP: Apple wants its new licence accepted first. Only the account's owner can: developer.apple.com/account")
        return d


def die(what, d=None): sys.exit('STOP: ' + what + ('\n' + json.dumps(d.get('errors', d))[:900] if d else ''))
def good(what, d):
    if d.get('_status', 200) >= 300: die(what, d)
    return d


def versions(): return good('the versions', req('GET', f'/v1/apps/{APP}/appStoreVersions?filter[platform]=IOS&limit=10&fields[appStoreVersions]=versionString,appStoreState,releaseType,copyright'))['data']
def live():      # (Apple says READY_FOR_SALE of older ones too: the highest number is the one people get)
    v = [x for x in versions() if x['attributes']['appStoreState'] == 'READY_FOR_SALE']; return max(v, key=lambda x: [int(n) for n in x['attributes']['versionString'].split('.')]) if v else die('no version is on sale')
def build(number):
    b = good('the build', req('GET', f'/v1/builds?filter[app]={APP}&filter[version]={number}&limit=1'))['data']
    if not b: die(f'Apple has no build {number} yet')
    if b[0]['attributes']['processingState'] != 'VALID': die(f"build {number} is not ready: {b[0]['attributes']['processingState']}")
    return b[0]['id']


def status():
    for v in versions()[:4]: print('store  ', v['attributes']['versionString'], v['attributes']['appStoreState'])
    for b in good('the builds', req('GET', f'/v1/builds?filter[app]={APP}&sort=-uploadedDate&limit=4'))['data']:
        r = req('GET', f"/v1/builds/{b['id']}/betaAppReviewSubmission").get('data')
        print('build  ', b['attributes']['version'], b['attributes']['processingState'], b['attributes']['uploadedDate'], '| testers:', r['attributes']['betaReviewState'] if r else 'not sent to them')
    for s in good('the reviews', req('GET', f'/v1/reviewSubmissions?filter[app]={APP}&limit=3')).get('data', []): print('review ', s['id'], s['attributes'].get('state'), s['attributes'].get('submittedDate'))


def upload(folder):
    ipa = [f for f in os.listdir(folder) if f.endswith('.ipa')]
    if len(ipa) != 1: die('one .ipa is wanted in ' + folder)
    sys.exit(subprocess.call(['xcrun', 'altool', '--upload-app', '-f', os.path.join(folder, ipa[0]), '-t', 'ios', '--apiKey', KEY, '--apiIssuer', ISSUER]))


def testflight(number):
    b = build(number); d = req('POST', f'/v1/betaGroups/{GROUP}/relationships/builds', {'data': [{'type': 'builds', 'id': b}]})
    if d.get('_status', 200) >= 300 and d['_status'] != 409: die('the testers\' group', d)
    print("build", number, "is in the testers' group")
    d = req('POST', '/v1/betaAppReviewSubmissions', {'data': {'type': 'betaAppReviewSubmissions', 'relationships': {'build': {'data': {'type': 'builds', 'id': b}}}}})
    print('beta review:', d['data']['attributes']['betaReviewState'] if 'data' in d else json.dumps(d.get('errors', d))[:300])


def store(ver, number, text, submit):
    news = open(text, encoding='utf-8').read().strip()
    if not 20 < len(news) <= 4000: die(f'"What\'s new" has {len(news)} characters (at most 4000)')
    b, old = build(number), live()
    if old['attributes']['versionString'] == ver: die(ver + ' is on sale already')
    print('on sale now:', old['attributes']['versionString'])
    f = next((v for v in versions() if v['attributes']['versionString'] == ver), None)
    if not f:
        a = {'platform': 'IOS', 'versionString': ver, 'releaseType': 'AFTER_APPROVAL'}
        if old['attributes'].get('copyright'): a['copyright'] = old['attributes']['copyright']
        f = good('making the version', req('POST', '/v1/appStoreVersions', {'data': {'type': 'appStoreVersions', 'attributes': a, 'relationships': {'app': {'data': {'type': 'apps', 'id': APP}}, 'build': {'data': {'type': 'builds', 'id': b}}}}}))['data']
        print('version', ver, 'made')
    new = f['id']; have = req('GET', f'/v1/appStoreVersions/{new}/build').get('data')
    if not have or have['id'] != b: good('the build into the version', req('PATCH', f'/v1/appStoreVersions/{new}/relationships/build', {'data': {'type': 'builds', 'id': b}}))
    print('build', number, 'is in it')
    was = good('the old text', req('GET', f"/v1/appStoreVersions/{old['id']}/appStoreVersionLocalizations"))['data']; now = good('the new text', req('GET', f'/v1/appStoreVersions/{new}/appStoreVersionLocalizations'))['data']; shots = 0
    for o in was:
        a = o['attributes']; n = next((x for x in now if x['attributes']['locale'] == a['locale']), None)
        if not n:
            n = good('the text', req('POST', '/v1/appStoreVersionLocalizations', {'data': {'type': 'appStoreVersionLocalizations', 'attributes': {k: a[k] for k in ('locale', 'description', 'keywords', 'promotionalText', 'supportUrl', 'marketingUrl') if a.get(k)}, 'relationships': {'appStoreVersion': {'data': {'type': 'appStoreVersions', 'id': new}}}}}))['data']
        good("What's new", req('PATCH', f"/v1/appStoreVersionLocalizations/{n['id']}", {'data': {'type': 'appStoreVersionLocalizations', 'id': n['id'], 'attributes': {'whatsNew': news}}}))
        s = good('the pictures', req('GET', f"/v1/appStoreVersionLocalizations/{n['id']}/appScreenshotSets?include=appScreenshots")); k = sum(i['type'] == 'appScreenshots' for i in s.get('included', [])); shots += k
        print('text', a['locale'], '| "What\'s new"', len(news), 'characters | pictures', k)
    if not shots: die('no pictures in the new version: they must be there before it is sent')
    r = good('the review notes', req('GET', f"/v1/appStoreVersions/{old['id']}/appStoreReviewDetail")).get('data'); q = req('GET', f'/v1/appStoreVersions/{new}/appStoreReviewDetail').get('data')
    if not r: die('the version on sale has no review notes to copy')
    a = {k: r['attributes'].get(k) for k in ('contactFirstName', 'contactLastName', 'contactPhone', 'contactEmail', 'demoAccountRequired', 'notes')}
    if q: good('the review notes', req('PATCH', f"/v1/appStoreReviewDetails/{q['id']}", {'data': {'type': 'appStoreReviewDetails', 'id': q['id'], 'attributes': a}}))
    else: good('the review notes', req('POST', '/v1/appStoreReviewDetails', {'data': {'type': 'appStoreReviewDetails', 'attributes': a, 'relationships': {'appStoreVersion': {'data': {'type': 'appStoreVersions', 'id': new}}}}}))
    print('review notes copied:', len(a['notes'] or ''), 'characters')
    if not submit: print('DRY RUN: everything is there, nothing has been sent (--submit)'); return
    s = good('opening the review', req('POST', '/v1/reviewSubmissions', {'data': {'type': 'reviewSubmissions', 'attributes': {'platform': 'IOS'}, 'relationships': {'app': {'data': {'type': 'apps', 'id': APP}}}}}))['data']['id']
    good('the version into the review', req('POST', '/v1/reviewSubmissionItems', {'data': {'type': 'reviewSubmissionItems', 'relationships': {'reviewSubmission': {'data': {'type': 'reviewSubmissions', 'id': s}}, 'appStoreVersion': {'data': {'type': 'appStoreVersions', 'id': new}}}}}))
    d = good('sending it', req('PATCH', f'/v1/reviewSubmissions/{s}', {'data': {'type': 'reviewSubmissions', 'id': s, 'attributes': {'submitted': True}}}))
    print('SENT to Apple:', d['data']['attributes'].get('state'), '| review', s)


if __name__ == '__main__':
    a = sys.argv[1:]; ok = {'status': 1, 'upload': 2, 'testflight': 2, 'store': 4}; submit = '--submit' in a; a = [x for x in a if x != '--submit']
    if not a or len(a) != ok.get(a[0]): sys.exit(__doc__)
    if a[0] == 'upload': upload(a[1])
    req.token = token()
    if a[0] == 'status': status()
    elif a[0] == 'testflight': testflight(a[1])
    else: store(a[1], a[2], a[3], submit)
