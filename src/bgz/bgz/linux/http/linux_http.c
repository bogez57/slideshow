////////////////////////////////
//~ bgz: HTTP, Linux
//
// libcurl, one easy handle per request. Its write callback hands each piece
// to on_body (or keeps it); its progress callback, called about every
// HTTP_CANCEL_CHECK_MS and on every piece, asks cancelled. Proxies come from
// the environment (https_proxy, no_proxy), which is how Linux sets them.
// timeout_ms bounds connecting and each wait for the next piece, as
// WinHTTP's timeouts do, not the whole request - a streamed answer may take
// minutes.

#include <curl/curl.h>

typedef struct LNX_HttpCall LNX_HttpCall;
struct LNX_HttpCall
{
   HttpRequestParams* params;
   Arena*             arena;
   String8List        body_pieces;
   CURL*              curl;
   U32                status;
   B32                cancelled;
};

global pthread_once_t lnx_http_once = PTHREAD_ONCE_INIT;

internal void
LNX_HttpGlobalInit(void) {
   curl_global_init(CURL_GLOBAL_DEFAULT);
}

internal size_t
LNX_HttpWrite(char* data, size_t size, size_t count, void* user) {
   LNX_HttpCall* call = (LNX_HttpCall*)user;
   String8       piece = str8((U8*)data, size * count);
   size_t        result = size * count;

   if (call->status == 0) {
      long status = 0;
      curl_easy_getinfo(call->curl, CURLINFO_RESPONSE_CODE, &status);
      call->status = (U32)status;
   }

   if (call->params->on_body != 0) {
      if (!call->params->on_body(call->params->user, call->status, piece)) {
         call->cancelled = 1;
         result = 0; // a short count stops the transfer
      }
   }
   else {
      str8_list_push(call->arena, &call->body_pieces, push_str8_copy(call->arena, piece));
   }

   return result;
}

internal int
LNX_HttpProgress(void* user, curl_off_t dl_total, curl_off_t dl_now, curl_off_t ul_total, curl_off_t ul_now) {
   UnusedVariable(dl_total);
   UnusedVariable(dl_now);
   UnusedVariable(ul_total);
   UnusedVariable(ul_now);
   LNX_HttpCall* call = (LNX_HttpCall*)user;
   int           result = 0;
   if (call->params->cancelled != 0 && call->params->cancelled(call->params->user)) {
      call->cancelled = 1;
      result = 1;
   }
   return result;
}

exported HttpResult
HttpRequest(Arena* arena, HttpRequestParams* params) {
   HttpResult   result = {0};
   Temp         scratch = scratch_begin(&arena, 1);
   LNX_HttpCall call = {0};
   call.params = params;
   call.arena = scratch.arena;

   pthread_once(&lnx_http_once, LNX_HttpGlobalInit);
   CURL* curl = curl_easy_init();
   call.curl = curl;

   if (curl == 0) {
      result.error = str8_copy(arena, str8_lit("libcurl could not start a request"));
   }
   else {
      String8            method = params->method.size != 0 ? params->method : str8_lit("GET");
      struct curl_slist* headers = 0;

      for (U64 i = 0; i < params->header_count; i += 1) {
         String8 line = push_str8f(scratch.arena, "%S: %S", params->headers[i].name, params->headers[i].value);
         headers = curl_slist_append(headers, (char*)line.str);
      }

      curl_easy_setopt(curl, CURLOPT_URL, (char*)push_str8_copy(scratch.arena, params->url).str);
      curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, (char*)push_str8_copy(scratch.arena, method).str);
      curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
      curl_easy_setopt(curl, CURLOPT_USERAGENT, "bgz");
      curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
      curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
      if (params->body.size != 0) {
         curl_easy_setopt(curl, CURLOPT_POSTFIELDS, (char*)params->body.str);
         curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)params->body.size);
      }

      U64 timeout_ms = params->timeout_ms != 0 ? params->timeout_ms : 30000;
      curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, (long)Min(timeout_ms, 0x7fffffff));
      curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
      curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, (long)Max(1, timeout_ms / 1000));

      curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, LNX_HttpWrite);
      curl_easy_setopt(curl, CURLOPT_WRITEDATA, &call);
      curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
      curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, LNX_HttpProgress);
      curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &call);

      CURLcode code = curl_easy_perform(curl);

      long status = 0;
      curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
      result.answered = status != 0;
      result.status = (U32)status;
      result.done = code == CURLE_OK;
      result.cancelled = call.cancelled;

      if (params->on_body == 0 && result.done) {
         result.body = str8_list_join(arena, &call.body_pieces, 0);
      }

      if (!result.done && !result.cancelled) {
         result.error = push_str8f(arena, "%s (curl error %u)", curl_easy_strerror(code), (U32)code);
      }

      curl_slist_free_all(headers);
      curl_easy_cleanup(curl);
   }

   scratch_end(scratch);
   return result;
}
