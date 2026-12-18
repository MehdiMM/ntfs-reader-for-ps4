from PIL import Image,ImageDraw
for i,name in enumerate(['Browser','Confirm','Copy','PS4','Local install']):
 im=Image.frombytes('RGB',(1920,1080),open(str(i)+'.raw','rb').read(),'raw','BGRX')
 im.save('../outputs/v1.02/'+str(i+1)+' - '+name+'.png')
 im.resize((768,432)).save(str(i)+'.png')
ic=Image.frombytes('RGB',(512,512),open('app.raw','rb').read(),'raw','BGRX')
ic.save('icon.png')
ic.save('../outputs/v1.02/Port Icon.png')
