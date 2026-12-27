package app.thecity.game;

import android.app.Activity;
import android.graphics.Color;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.WindowManager;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.util.HashMap;
import java.util.Map;

/** Shows the browser version full screen. Every file comes from inside the app, so it needs no internet. Its one permission is to vibrate. */
public class MainActivity extends Activity {
    // A name Google keeps free for this. Nothing is ever sent to it.
    private static final String HOME = "https://appassets.androidplatform.net/";
    private WebView view;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 28) {
            try {      // draw beside the camera hole too
                WindowManager.LayoutParams p = getWindow().getAttributes();
                WindowManager.LayoutParams.class.getField("layoutInDisplayCutoutMode").setInt(p, 1);
                getWindow().setAttributes(p);
            } catch (Exception ignored) { }
        }
        view = new WebView(this);
        view.setBackgroundColor(Color.BLACK);
        WebSettings s = view.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setMediaPlaybackRequiresUserGesture(false);
        s.setAllowFileAccess(false);
        s.setAllowContentAccess(false);
        s.setTextZoom(100);
        view.setWebViewClient(new WebViewClient() {
            @Override
            public WebResourceResponse shouldInterceptRequest(WebView v, WebResourceRequest r) { return answer(r.getUrl().toString(), r.getUrl().getPath()); }

            @Override
            public boolean shouldOverrideUrlLoading(WebView v, String url) { return !url.startsWith(HOME); }
        });
        setContentView(view);
        hideBars();
        view.loadUrl(HOME + "index.html");
    }

    private WebResourceResponse answer(String url, String path) {
        if (url.startsWith(HOME) && path != null && path.length() > 1) {
            try {
                Map<String, String> head = new HashMap<String, String>();
                head.put("Cache-Control", "no-store");
                return new WebResourceResponse(type(path), path.endsWith(".mp4") || path.endsWith(".woff2") ? null : "utf-8", 200, "OK", head, getAssets().open("web" + path));
            } catch (IOException ignored) { }
        }
        return new WebResourceResponse("text/plain", "utf-8", 404, "Not found", new HashMap<String, String>(), new ByteArrayInputStream(new byte[0]));
    }

    private static String type(String path) {
        if (path.endsWith(".html")) return "text/html";
        if (path.endsWith(".js")) return "text/javascript";
        if (path.endsWith(".css")) return "text/css";
        if (path.endsWith(".mp4")) return "video/mp4";
        if (path.endsWith(".woff2")) return "font/woff2";
        return "application/octet-stream";
    }

    private void hideBars() {
        view.setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }

    @Override
    public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) hideBars();
    }

    /** Back works like Esc: it pauses, or goes back a page. On the title screen it leaves the game. */
    @Override
    public void onBackPressed() {
        view.evaluateJavascript("(function(){var t=blame.s.phase==='title'&&blame.s.page==='main';if(!t)dispatchEvent(new KeyboardEvent('keydown',{code:'Escape'}));return t})()", new android.webkit.ValueCallback<String>() {
            @Override
            public void onReceiveValue(String leave) { if (!"false".equals(leave)) moveTaskToBack(true); }
        });
    }

    @Override
    protected void onPause() {
        view.evaluateJavascript("dispatchEvent(new Event('blur'))", null);
        view.onPause();
        super.onPause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        view.onResume();
    }

    @Override
    protected void onDestroy() {
        view.destroy();
        super.onDestroy();
    }
}
