package dev.vay.music;
import android.app.*;
import android.content.*;
import android.database.Cursor;
import android.media.*;
import android.media.session.*;
import android.net.Uri;
import android.os.*;
import android.provider.MediaStore;
import android.view.*;
import android.widget.*;
import java.util.*;

public final class Music extends Activity {
 static final class Song {
  final String name; final Uri uri;
  Song(String name,Uri uri){this.name=name;this.uri=uri;}
  public String toString(){return name;}
 }
 static final List<Song> queue=new ArrayList<>();
 final ArrayList<Song> all=new ArrayList<>(),shown=new ArrayList<>();
 ArrayAdapter<Song> adapter;
 EditText search; TextView status; SeekBar seek;
 final Handler ui=new Handler(Looper.getMainLooper());
 void action(String a,Uri uri){
  Intent i=new Intent(this,Playback.class).setAction(a);
  if(uri!=null)i.setData(uri).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
  startForegroundService(i);
 }
 int px(int n){return (int)(getResources().getDisplayMetrics().density*n);}
 Button btn(LinearLayout row,String name,Runnable task){
  Button b=new Button(this);b.setText(name);b.setAllCaps(false);b.setTextColor(0xff1ed760);
  b.setOnClickListener(v->task.run());row.addView(b,new LinearLayout.LayoutParams(0,-2,1));return b;
 }
 public void onCreate(Bundle state){
  super.onCreate(state);
  LinearLayout col=new LinearLayout(this);col.setOrientation(1);col.setBackgroundColor(0xff121212);
  col.setOnApplyWindowInsetsListener((v,in)->{v.setPadding(px(14),in.getSystemWindowInsetTop()+px(12),px(14),in.getSystemWindowInsetBottom()+px(10));return in;});
  setContentView(col);TextView title=new TextView(this);title.setText("Your library");title.setTextSize(30);title.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);col.addView(title);
  LinearLayout bar=new LinearLayout(this);col.addView(bar);
  btn(bar,"Scan device",()->{
   String perm=Build.VERSION.SDK_INT>=33?"android.permission.READ_MEDIA_AUDIO":"android.permission.READ_EXTERNAL_STORAGE";
   if(checkSelfPermission(perm)!=0)requestPermissions(new String[]{perm},1);else scan();
  });
  btn(bar,"Open audio",()->startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("audio/*").addCategory(Intent.CATEGORY_OPENABLE),2));
  search=new EditText(this);search.setSingleLine();search.setHint("Search music");col.addView(search);
  ListView list=new ListView(this);adapter=new ArrayAdapter<>(this,android.R.layout.simple_list_item_1,shown);
  list.setAdapter(adapter);col.addView(list,new LinearLayout.LayoutParams(-1,0,1));
  list.setOnItemClickListener((p,v,index,id)->{queue.clear();queue.addAll(shown);Playback.index=index;action("load",null);});
  search.addTextChangedListener(new android.text.TextWatcher(){
   public void beforeTextChanged(CharSequence s,int i,int j,int k){}
   public void onTextChanged(CharSequence s,int i,int j,int k){}
   public void afterTextChanged(android.text.Editable s){filter();}
  });
  status=new TextView(this);status.setTextSize(17);status.setMaxLines(2);col.addView(status);
  seek=new SeekBar(this);col.addView(seek);
  seek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
   public void onStartTrackingTouch(SeekBar b){}public void onProgressChanged(SeekBar b,int v,boolean user){}
   public void onStopTrackingTouch(SeekBar b){if(Playback.ready)Playback.player.seekTo(b.getProgress());}
  });
  LinearLayout controls=new LinearLayout(this);col.addView(controls);
  btn(controls,"Previous",()->action("prev",null));btn(controls,"Play / pause",()->action("toggle",null));btn(controls,"Next",()->action("next",null));
  if(state==null&&Intent.ACTION_VIEW.equals(getIntent().getAction())){
   Uri uri=getIntent().getData();if(uri!=null&&"content".equals(uri.getScheme()))action("open",uri);
  }
 }
 void filter(){
  String q=search.getText().toString().toLowerCase(Locale.ROOT);shown.clear();
  for(Song s:all)if(s.name.toLowerCase(Locale.ROOT).contains(q))shown.add(s);
  adapter.notifyDataSetChanged();
 }
 public void onRequestPermissionsResult(int r,String[] p,int[] g){if(r==1&&g.length>0&&g[0]==0)scan();}
 protected void onActivityResult(int r,int code,Intent i){if(r==2&&code==RESULT_OK&&i!=null&&i.getData()!=null)action("open",i.getData());}
 void scan(){
  new Thread(()->{
   ArrayList<Song> songs=new ArrayList<>();Uri root=MediaStore.Audio.Media.EXTERNAL_CONTENT_URI;
   try(Cursor c=getContentResolver().query(root,new String[]{"_id","title","artist"},"duration>10000",null,"title ASC")){
    while(c!=null&&c.moveToNext())songs.add(new Song(c.getString(1)+"  ·  "+c.getString(2),ContentUris.withAppendedId(root,c.getLong(0))));
   }catch(Exception e){runOnUiThread(()->Toast.makeText(this,"Cannot read library",Toast.LENGTH_LONG).show());return;}
   runOnUiThread(()->{all.clear();all.addAll(songs);filter();});
  }).start();
 }
 final Runnable update=new Runnable(){public void run(){
  status.setText(Playback.title);if(Playback.ready&&!seek.isPressed()){seek.setMax(Playback.player.getDuration());seek.setProgress(Playback.player.getCurrentPosition());}
  ui.postDelayed(this,500);
 }};
 public void onResume(){super.onResume();ui.post(update);}
 public void onPause(){ui.removeCallbacks(update);super.onPause();}
 public static final class Playback extends Service {
  static int index;static MediaPlayer player;static boolean ready;static String title="Choose a track";
  MediaSession session;AudioManager audio;AudioFocusRequest focus;
  public IBinder onBind(Intent i){return null;}
  public void onCreate(){
   super.onCreate();
   getSystemService(NotificationManager.class).createNotificationChannel(new NotificationChannel("play","Playback",NotificationManager.IMPORTANCE_LOW));
   audio=getSystemService(AudioManager.class);
   focus=new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN).setOnAudioFocusChangeListener(f->{if(f<0&&ready){player.pause();notifyState();}}).build();
   session=new MediaSession(this,"VAY Music");session.setActive(true);
   session.setCallback(new MediaSession.Callback(){
    public void onPlay(){resumeMusic();}
    public void onPause(){if(ready){player.pause();notifyState();}}
    public void onSkipToNext(){step(1);}public void onSkipToPrevious(){step(-1);}
    public void onSeekTo(long t){if(ready){player.seekTo((int)t);notifyState();}}
    public void onStop(){stopSelf();}
   });
  }
  void resumeMusic(){if(ready&&audio.requestAudioFocus(focus)==AudioManager.AUDIOFOCUS_REQUEST_GRANTED)player.start();notifyState();}
  Notification.Action button(int code,String a,String label,int icon){
   return new Notification.Action.Builder(android.graphics.drawable.Icon.createWithResource(this,icon),label,
    PendingIntent.getService(this,code,new Intent(this,Playback.class).setAction(a),PendingIntent.FLAG_IMMUTABLE)).build();
  }
  void notifyState(){
   boolean playing=ready&&player.isPlaying();
   session.setPlaybackState(new PlaybackState.Builder().setActions(PlaybackState.ACTION_PLAY|PlaybackState.ACTION_PAUSE|PlaybackState.ACTION_SKIP_TO_NEXT|PlaybackState.ACTION_SKIP_TO_PREVIOUS|PlaybackState.ACTION_SEEK_TO|PlaybackState.ACTION_STOP).setState(playing?PlaybackState.STATE_PLAYING:PlaybackState.STATE_PAUSED,ready?player.getCurrentPosition():0,playing?1f:0f).build());
   session.setMetadata(new MediaMetadata.Builder().putString(MediaMetadata.METADATA_KEY_TITLE,title).putLong(MediaMetadata.METADATA_KEY_DURATION,ready?player.getDuration():0).build());
   Notification n=new Notification.Builder(this,"play").setContentTitle(title).setSmallIcon(android.R.drawable.ic_media_play)
    .setContentIntent(PendingIntent.getActivity(this,0,new Intent(this,Music.class),PendingIntent.FLAG_IMMUTABLE))
    .addAction(button(1,"prev","Previous",android.R.drawable.ic_media_previous))
    .addAction(button(2,"toggle","Play / pause",playing?android.R.drawable.ic_media_pause:android.R.drawable.ic_media_play))
    .addAction(button(3,"next","Next",android.R.drawable.ic_media_next)).addAction(button(4,"stop","Stop",android.R.drawable.ic_delete))
    .setStyle(new Notification.MediaStyle().setMediaSession(session.getSessionToken()).setShowActionsInCompactView(0,1,2)).build();
   startForeground(7,n);
  }
  public int onStartCommand(Intent i,int flags,int id){
   notifyState();String a=i.getAction();
   if("open".equals(a)&&i.getData()!=null){
    Uri u=i.getData();String name="Local audio";
    try(Cursor c=getContentResolver().query(u,new String[]{"_display_name"},null,null,null)){if(c!=null&&c.moveToFirst())name=c.getString(0);}catch(Exception ignored){}
    queue.clear();queue.add(new Song(name,u));index=0;
   }
   if(queue.isEmpty()||"stop".equals(a))stopSelf();
   else if("toggle".equals(a)&&ready){if(player.isPlaying()){player.pause();notifyState();}else resumeMusic();}
   else step("next".equals(a)?1:"prev".equals(a)?-1:0);
   return START_NOT_STICKY;
  }
  void step(int delta){
   if(queue.isEmpty())return;index=Math.floorMod(index+delta,queue.size());Song song=queue.get(index);title=song.name;
   ready=false;if(player!=null)player.release();player=new MediaPlayer();
   try{
    player.setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).build());
    player.setWakeMode(this,PowerManager.PARTIAL_WAKE_LOCK);
    player.setDataSource(this,song.uri);
    player.setOnPreparedListener(p->{if(p==player){ready=true;resumeMusic();}});
    player.setOnCompletionListener(p->{if(p==player)step(1);});
    player.setOnErrorListener((p,a,b)->{if(p==player)stopSelf();return true;});
    player.prepareAsync();
   }catch(Exception e){Toast.makeText(this,"Cannot play audio",Toast.LENGTH_LONG).show();stopSelf();}
  }
  public void onDestroy(){
   ready=false;if(player!=null)player.release();player=null;title="Choose a track";
   audio.abandonAudioFocusRequest(focus);session.release();stopForeground(true);super.onDestroy();
  }
 }
}
