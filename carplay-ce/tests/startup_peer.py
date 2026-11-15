"""A phone peer sends initial ownership only after policy and RECORD succeed."""
def peer(text):
 a="elif number==meta['screenSetupSeq']:";assert text.count(a)==1;text=text.replace(a,"elif number==meta['recordSeq']:\n     assert status==200 and not body;endpoint_counts['recordRequests']+=1\n    "+a)
 a="encrypted_send(meta['initialSetupSeq'],2);initial=plistlib.loads(response(meta['initialSetupSeq'],True));encrypted_send(meta['screenSetupSeq'],3);response(meta['screenSetupSeq'],True)";assert text.count(a)==1
 text=text.replace(a,"encrypted_send(meta['initialSetupSeq'],2);initial=plistlib.loads(response(meta['initialSetupSeq'],True));encrypted_send(meta['recordSeq'],3);response(meta['recordSeq'],True);encrypted_send(meta['screenSetupSeq'],4);response(meta['screenSetupSeq'],True)")
 text=text.replace("encrypted_send(meta['screenTeardownSeq'],4)","encrypted_send(meta['screenTeardownSeq'],5)").replace("encrypted_send(meta['fullTeardownSeq'],5)","encrypted_send(meta['fullTeardownSeq'],6)")
 a="endpoint_errors=[];";assert text.count(a)==1;text=text.replace(a,"endpoint_counts['recordRequests']=0;"+a)
 a="info=plistlib.loads(body);";assert text.count(a)==1;text=text.replace(a,a+"assert info['modes']==dict(resources=[dict(resourceID=1,transferType=1,transferPriority=100,takeConstraint=100,borrowConstraint=100,unborrowConstraint=100)]);")
 return text
